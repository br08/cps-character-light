// Liga, desliga e ajusta a luz que ilumina a EVE (os DirectionalLightComponent "CharacterLight" de cada fase)
// pelo menu do CPS. Faz o que o script CharacterLightControl do UE4SS fazia, sem as teclas de ajuste.
//
// O menu desenha na thread de renderização e o jogo só pode ser tocado na dele. A página muda `settings`, e o
// tick aplica na luz.
#include "common.hpp"
#include "cps_log.hpp"
#include "ue/ue.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace {
constexpr float max_intensity = 10, min_temperature = 1700, max_temperature = 12000, max_specular = 5, max_pitch = 89,
                max_yaw = 180;
constexpr float search_seconds = 3; // entre uma busca e outra, enquanto a fase não tem a luz
constexpr float check_seconds = 1;  // para notar que a luz sumiu com um trecho da fase
constexpr float save_seconds = 1;   // depois da última mudança

struct Settings {
    bool enabled = true;
    float intensity = .5f, temperature = 6500, specular = 1;
    float pitch = 0, yaw = 0; // graus a partir do ângulo do jogo
    bool tint = false;        // desligado: a cor do jogo
    std::array<float, 3> color{1, 1, 1};
    bool operator==(const Settings&) const = default;
};

// FColor na memória: azul, verde, vermelho, alfa.
struct Color {
    uint8_t b = 0, g = 0, r = 0, a = 0;
    bool operator==(const Color&) const = default;
};

// Como o jogo deixou a luz, guardado antes da primeira mudança.
struct Light {
    ue::Weak object;
    std::string name;
    float intensity = 0;
    std::optional<float> temperature, specular;
    std::optional<ue::FRotator> angle;
    std::optional<Color> color;
    bool use_temperature = false, game_control = false, visible = true;
};

const cps_api* api = nullptr;
cps_client self = 0;
std::string config_file;
bool script_active = false;

std::mutex mutex; // os três abaixo
Settings settings;
bool apply_pending = false;
float save_timer = 0; // acima de 0: falta gravar

// Só na thread do jogo.
std::vector<Light> lights;
bool searching = true;
float search_timer = 0, check_timer = 0;

std::atomic<int> light_count{0};

template <class F> void guarded(const char* where, F&& f) {
    try {
        f();
    } catch (const std::exception& e) {
        cps::log::errorf("{}: {}", where, e.what());
    }
}

// ---- Configuração

float number(const cps::Json& j, const char* key, float fallback, float min, float max) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_number())
        return fallback;
    float v = it->get<float>();
    return std::isfinite(v) ? std::clamp(v, min, max) : fallback;
}

bool boolean(const cps::Json& j, const char* key, bool fallback) {
    auto it = j.find(key);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

Settings load_settings() {
    Settings s;
    if (!cps::fs::exists(cps::utf8_path(config_file)))
        return s;
    auto j = cps::Json::parse(cps::read_file(cps::utf8_path(config_file)));
    s.enabled = boolean(j, "enabled", s.enabled);
    s.intensity = number(j, "intensity", s.intensity, 0, max_intensity);
    s.temperature = number(j, "temperature", s.temperature, min_temperature, max_temperature);
    s.specular = number(j, "specular", s.specular, 0, max_specular);
    s.pitch = number(j, "pitch", s.pitch, -max_pitch, max_pitch);
    s.yaw = number(j, "yaw", s.yaw, -max_yaw, max_yaw);
    s.tint = boolean(j, "tint", s.tint);
    if (auto c = j.find("color"); c != j.end() && c->is_array() && c->size() == 3)
        for (size_t i = 0; i < 3; ++i)
            if ((*c)[i].is_number())
                s.color[i] = std::clamp((*c)[i].get<float>(), 0.f, 1.f);
    return s;
}

void save_settings(const Settings& s) {
    cps::atomic_write(cps::utf8_path(config_file), {{"enabled", s.enabled},
                                                    {"intensity", s.intensity},
                                                    {"temperature", s.temperature},
                                                    {"specular", s.specular},
                                                    {"pitch", s.pitch},
                                                    {"yaw", s.yaw},
                                                    {"tint", s.tint},
                                                    {"color", s.color}});
}

// ---- A luz

ue::UFunction* function_of(ue::UObject* o, const char* name) {
    return ue::find_function(reinterpret_cast<const ue::UStruct*>(ue::class_of(o)), name);
}

// O nome do parâmetro pela posição, para não depender de como o motor o chama. Mesmos deslocamentos do ue.cpp.
std::string parameter(ue::UFunction* f, int index) {
    auto field = ue::at<const ue::FField*>(f, 0x50);
    for (; field && index > 0; --index)
        field = ue::at<const ue::FField*>(field, 0x20);
    return field ? ue::name(ue::at<ue::FName>(field, 0x28)) : std::string{};
}

template <class... Args> bool call(ue::UObject* o, const char* name, const Args&... args) {
    auto f = function_of(o, name);
    if (!f)
        return false;
    ue::Call c(o, f);
    int index = 0;
    (c.arg(parameter(f, index++), args), ...);
    return c.run();
}

// Pela função do motor; sem ela, direto na propriedade, e a luz precisa ser refeita.
void set_float(ue::UObject* o, const char* function, const char* property, float value, bool& rebuild) {
    if (call(o, function, value))
        return;
    if (auto p = ue::get<float>(o, property); p && *p != value) {
        *p = value;
        rebuild = true;
    }
}

void set_use_temperature(ue::UObject* o, bool value, bool& rebuild) {
    if (call(o, "SetUseTemperature", value) || ue::get_bool(o, "bUseTemperature") == value)
        return;
    rebuild |= ue::set_bool(o, "bUseTemperature", value);
}

void set_angle(ue::UObject* o, const ue::FRotator& target, bool& rebuild) {
    auto p = ue::get<ue::FRotator>(o, "ViewDirToLightDirAdjustRot");
    if (!p || (std::abs(p->pitch - target.pitch) < .01f && std::abs(p->yaw - target.yaw) < .01f))
        return;
    *p = target;
    rebuild = true;
}

void set_color(ue::UObject* o, const Color& target, bool& rebuild) {
    auto p = ue::get<Color>(o, "LightColor");
    if (!p || (p->r == target.r && p->g == target.g && p->b == target.b))
        return;
    // bSRGB desligado: o motor guarda exatamente estes valores. Ligado, ele os clarearia.
    ue::FLinearColor linear{target.r / 255.f, target.g / 255.f, target.b / 255.f, 1};
    if (call(o, "SetLightColor", linear, false))
        return;
    *p = target;
    rebuild = true;
}

// O motor só vê o que foi escrito direto na luz quando ela é refeita.
void rebuild_light(ue::UObject* o, bool visible) {
    call(o, "SetVisibility", false, false);
    if (visible)
        call(o, "SetVisibility", true, false);
}

uint8_t to_byte(float v) {
    return static_cast<uint8_t>(std::lround(std::clamp(v, 0.f, 1.f) * 255));
}

void apply(const Light& light, const Settings& s) {
    auto o = light.object.get();
    if (!o)
        return;
    bool rebuild = false;
    // Com o controle do jogo ligado, ele passa por cima do brilho.
    if (ue::get_bool(o, "bSBControl"))
        rebuild = ue::set_bool(o, "bSBControl", false);
    set_use_temperature(o, true, rebuild);
    set_float(o, "SetTemperature", "Temperature", s.temperature, rebuild);
    set_float(o, "SetSpecularScale", "SpecularScale", s.specular, rebuild);
    if (light.angle)
        set_angle(o, {light.angle->pitch + s.pitch, light.angle->yaw + s.yaw, light.angle->roll}, rebuild);
    if (light.color)
        set_color(o, s.tint ? Color{to_byte(s.color[2]), to_byte(s.color[1]), to_byte(s.color[0]), 255} : *light.color,
                  rebuild);
    set_float(o, "SetIntensity", "Intensity", s.enabled ? s.intensity : 0, rebuild);
    if (rebuild)
        rebuild_light(o, true);
}

void restore(const Light& light) {
    auto o = light.object.get();
    if (!o)
        return;
    bool rebuild = false;
    if (light.temperature)
        set_float(o, "SetTemperature", "Temperature", *light.temperature, rebuild);
    set_use_temperature(o, light.use_temperature, rebuild);
    if (light.specular)
        set_float(o, "SetSpecularScale", "SpecularScale", *light.specular, rebuild);
    if (light.angle)
        set_angle(o, *light.angle, rebuild);
    if (light.color)
        set_color(o, *light.color, rebuild);
    set_float(o, "SetIntensity", "Intensity", light.intensity, rebuild);
    if (light.game_control)
        ue::set_bool(o, "bSBControl", true);
    rebuild_light(o, light.visible);
}

template <class T> std::optional<T> read(ue::UObject* o, const char* property) {
    auto p = ue::get<T>(o, property);
    return p ? std::optional<T>(*p) : std::nullopt;
}

// Percorre todos os objetos do jogo, então não roda a todo momento. true se achou uma luz nova.
bool find_lights() {
    std::array<void*, 512> found{};
    int count = std::min(api->find_objects("DirectionalLightComponent", found.data(), static_cast<int>(found.size())),
                         static_cast<int>(found.size()));
    bool added = false;
    for (int i = 0; i < count; ++i) {
        auto o = static_cast<ue::UObject*>(found[static_cast<size_t>(i)]);
        if (!ue::alive(o) || ue::is_default(o))
            continue;
        auto name = ue::path(o);
        if (name.find("CharacterLight") == std::string::npos ||
            std::any_of(lights.begin(), lights.end(), [&](const Light& l) { return l.object.get() == o; }))
            continue;
        auto intensity = read<float>(o, "Intensity");
        if (!intensity) {
            cps::log::warnf("No brightness to adjust in {}", name);
            continue;
        }
        Light light;
        light.object = ue::Weak(o);
        light.name = name;
        light.intensity = *intensity;
        light.temperature = read<float>(o, "Temperature");
        light.specular = read<float>(o, "SpecularScale");
        light.angle = read<ue::FRotator>(o, "ViewDirToLightDirAdjustRot");
        light.color = read<Color>(o, "LightColor");
        light.use_temperature = ue::get_bool(o, "bUseTemperature");
        light.game_control = ue::get_bool(o, "bSBControl");
        light.visible = ue::get_bool(o, "bVisible", true);
        cps::log::infof("Light found: {} (brightness {}, temperature {}, specular {}, adjustable: angle {}, color {})", name,
                        light.intensity, light.temperature.value_or(-1), light.specular.value_or(-1),
                        light.angle ? "yes" : "no", light.color ? "yes" : "no");
        lights.push_back(std::move(light));
        added = true;
    }
    return added;
}

void search_in(float seconds) {
    searching = true;
    search_timer = seconds;
}

void tick(float dt) {
    if ((check_timer -= dt) <= 0) {
        check_timer = check_seconds;
        if (std::erase_if(lights, [](const Light& l) { return !l.object.get(); }))
            search_in(0);
    }
    bool found = false;
    if (searching && (search_timer -= dt) <= 0) {
        found = find_lights();
        searching = lights.empty();
        search_timer = search_seconds;
    }
    light_count = static_cast<int>(lights.size());

    Settings now;
    bool apply_now, save_now;
    {
        std::lock_guard lock(mutex);
        now = settings;
        apply_now = std::exchange(apply_pending, false) || found;
        save_now = save_timer > 0 && (save_timer -= dt) <= 0;
    }
    if (apply_now)
        for (auto& light : lights)
            apply(light, now);
    if (save_now)
        save_settings(now);
}

// ---- O que o CPS chama

// Com a trava na mão.
void changed() {
    apply_pending = true;
    save_timer = save_seconds;
}

void on_tick(void*, float dt) {
    guarded("Light adjustment", [&] { tick(dt); });
}

void on_event(void*, const cps_event* e) {
    if (e->type == CPS_EVENT_PLAYER_SPAWNED)
        search_in(1); // a fase acabou de carregar
    else if (e->type == CPS_EVENT_MENU_OPENED)
        search_in(0); // pode haver luz nova num trecho que carregou depois
}

void on_toggle(void*) {
    guarded("Light hotkey", [] {
        Settings now;
        {
            std::lock_guard lock(mutex);
            settings.enabled = !settings.enabled;
            changed();
            now = settings;
        }
        bool dark = now.enabled && now.intensity <= 0;
        cps_notification note{sizeof(note), nullptr,
                              !now.enabled ? "Light off"
                              : dark       ? "Light on, but brightness is 0"
                                           : "Light on",
                              dark ? CPS_NOTIFY_WARNING : CPS_NOTIFY_INFO, 0};
        api->notify(self, &note);
    });
}

void draw(void*, const cps_ui* ui, const cps_rect*) {
    Settings before;
    {
        std::lock_guard lock(mutex);
        before = settings;
    }
    auto s = before;
    ui->heading("Character Light Control");
    ui->text_dim(light_count > 0 ? "The plugin is controlling the light in this level. Changes show up instantly."
                                 : "This level doesn't have EVE's light yet. Your settings will apply when it appears.");
    if (script_active)
        ui->text("The UE4SS script CharacterLightControl is also enabled, and both change the same light. "
                 "Turn off the script.");
    int enabled = s.enabled, tint = s.tint;
    if (ui->toggle("Light on", &enabled))
        s.enabled = enabled != 0;
    ui->slider("Brightness", &s.intensity, 0, max_intensity, "%.2f");
    ui->slider("Specular", &s.specular, 0, max_specular, "%.2f");
    ui->rule();
    ui->heading("Color");
    ui->slider("Temperature (K)", &s.temperature, min_temperature, max_temperature, "%.0f");
    if (ui->toggle("Use custom color", &tint))
        s.tint = tint != 0;
    if (s.tint) {
        float rgba[4] = {s.color[0], s.color[1], s.color[2], 1};
        if (ui->color("Light color", rgba))
            for (size_t i = 0; i < 3; ++i)
                s.color[i] = std::clamp(rgba[i], 0.f, 1.f);
    }
    ui->rule();
    ui->heading("Angle");
    ui->slider("Vertical", &s.pitch, -max_pitch, max_pitch, "%.0f°");
    ui->slider("Horizontal", &s.yaw, -max_yaw, max_yaw, "%.0f°");
    ui->rule();
    if (ui->button("Reset to defaults")) {
        s = Settings{};
        s.enabled = before.enabled;
    }
    if (s == before)
        return;
    std::lock_guard lock(mutex);
    // A tecla pode ter mudado isto enquanto a página era desenhada.
    if (s.enabled == before.enabled)
        s.enabled = settings.enabled;
    settings = s;
    changed();
}

bool start(const cps_plugin* plugin) {
    self = plugin->client;
    cps::log::bind(api, self);
    std::string error;
    if (!ue::init(api->engine(), error)) {
        cps::log::error(error);
        return false;
    }
    char path[1024];
    if (!api->config_path(self, "settings.json", path, sizeof(path))) {
        cps::log::error("CPS did not provide the settings folder");
        return false;
    }
    config_file = path;
    guarded("Reading settings", [] { settings = load_settings(); });
    if (api->folder(self, CPS_FOLDER_GAME, path, sizeof(path)))
        script_active = cps::fs::exists(cps::utf8_path(path) / "ue4ss/Mods/CharacterLightControl/enabled.txt");
    if (script_active)
        cps::log::warn("The UE4SS script CharacterLightControl is also enabled; both change the same light");

    api->subscribe(self, CPS_EVENT_BIT(CPS_EVENT_PLAYER_SPAWNED) | CPS_EVENT_BIT(CPS_EVENT_MENU_OPENED), on_event,
                   nullptr);
    api->on_game_tick(self, on_tick, nullptr);
    static const cps_tab sidebar{sizeof(cps_tab), "light", "Character Light Control", "\xef\x83\xab", CPS_TAB_SIDEBAR,
                                 draw,            nullptr, nullptr};
    static const cps_tab page{sizeof(cps_tab), "page",  "Character Light Control", nullptr, CPS_TAB_PLUGIN,
                              draw,            nullptr, nullptr};
    api->add_tab(self, &sidebar);
    api->add_tab(self, &page);
    constexpr uint32_t f9 = 0x78;
    cps_hotkey toggle{sizeof(cps_hotkey), "toggle", "Turn the light on or off", f9, 0, 0, 0, on_toggle, nullptr,
                      nullptr};
    cps_conflict clash{};
    clash.size = sizeof(clash);
    if (api->add_hotkey(self, &toggle, &clash) && clash.found)
        cps::log::warnf("{} is also used by {} ({})", clash.binding, clash.label, clash.owner_name);
    cps::log::info("Ready");
    return true;
}
} // namespace

extern "C" __declspec(dllexport) int cps_plugin_load(const cps_api* host, const cps_plugin* plugin) {
    api = host;
    bool ok = false;
    guarded("Startup", [&] { ok = start(plugin); });
    return ok;
}

// Ao descarregar pelo menu, a luz volta a ser a do jogo.
extern "C" __declspec(dllexport) void cps_plugin_unload() {
    guarded("Shutdown", [] {
        for (auto& light : lights)
            restore(light);
        lights.clear();
        std::lock_guard lock(mutex);
        if (save_timer > 0)
            save_settings(settings);
        save_timer = 0;
    });
}
