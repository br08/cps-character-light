// Carrega a DLL do plugin fora do jogo, com um CPS e um motor de mentira que usam a mesma organização de memória
// que o ue.cpp do SDK lê. Uso: harness.exe <character_light.dll>
#include <Windows.h>
#include <cps_api.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
int failures = 0, checks = 0;

void check(bool ok, const std::string& what) {
    ++checks;
    if (!ok)
        ++failures;
    std::printf("%s %s\n", ok ? "  ok  " : "FALHOU", what.c_str());
}

bool same(float a, float b) {
    return std::abs(a - b) < .001f;
}

// ---- Motor de mentira

using Block = std::vector<uint8_t>;
std::deque<Block> memory;

uint8_t* allocate(size_t size) {
    return memory.emplace_back(size, uint8_t(0)).data();
}

template <class T> T& at(void* base, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

struct Name {
    int32_t index, number;
};

struct Item {
    void* object;
    int32_t flags, cluster, serial, pad;
};

uint8_t *name_pool, *name_block, *object_array;
uint32_t name_cursor = 0;
std::map<std::string, Name> names;
Item* items;
int32_t object_total = 0;
void* vtable[128];

Name name(const std::string& text) {
    if (auto it = names.find(text); it != names.end())
        return it->second;
    at<uint16_t>(name_block, name_cursor) = static_cast<uint16_t>(text.size() << 6);
    std::memcpy(name_block + name_cursor + 2, text.data(), text.size());
    Name n{static_cast<int32_t>(name_cursor / 2), 0};
    name_cursor = (name_cursor + 2 + static_cast<uint32_t>(text.size()) + 1) & ~1u;
    at<uint32_t>(name_pool, 0xC) = name_cursor;
    return names[text] = n;
}

std::string text_of(Name n) {
    for (auto& [text, value] : names)
        if (value.index == n.index)
            return text;
    return "?";
}

constexpr size_t light_size = 0x400;

void* object(void* type, const std::string& label, void* outer, size_t size = light_size) {
    auto o = allocate(size);
    at<void*>(o, 0) = vtable;
    at<int32_t>(o, 0xC) = object_total;
    at<void*>(o, 0x10) = type;
    at<Name>(o, 0x18) = name(label);
    at<void*>(o, 0x20) = outer;
    items[object_total++] = {o, 0, 0, 0, 0};
    at<int32_t>(object_array, 0x10 + 0x14) = object_total;
    return o;
}

void property(void* owner, const std::string& label, const std::string& type, int size, int offset, int mask = 1) {
    auto kind = allocate(16);
    at<Name>(kind, 0) = name(type);
    auto p = allocate(0x100);
    at<void*>(p, 0x8) = kind;
    at<Name>(p, 0x28) = name(label);
    at<int32_t>(p, 0x3C) = size;
    at<int32_t>(p, 0x4C) = offset;
    at<uint8_t>(p, 0x7A) = at<uint8_t>(p, 0x7B) = static_cast<uint8_t>(mask);
    auto link = &at<void*>(owner, 0x50);
    while (*link)
        link = &at<void*>(*link, 0x20);
    *link = p;
}

struct Parameter {
    const char *name, *type;
    int size;
};

void function(void* type, const std::string& label, std::vector<Parameter> parameters) {
    auto f = object(nullptr, label, type);
    int offset = 0;
    for (auto& p : parameters) {
        property(f, p.name, p.type, p.size, offset);
        offset += p.size;
    }
    at<uint16_t>(f, 0xB6) = static_cast<uint16_t>(offset);
    at<void*>(f, 0x28) = at<void*>(type, 0x48);
    at<void*>(type, 0x48) = f;
}

enum : size_t { o_intensity = 0x200, o_color = 0x204, o_temperature = 0x208, o_specular = 0x20C, o_angle = 0x210, o_bits = 0x220 };
enum : uint8_t { bit_use_temperature = 1, bit_visible = 2, bit_control = 4, bit_neighbour = 8 };
int rebuilds = 0;

uint8_t to_srgb(float v) {
    return static_cast<uint8_t>(std::lround((v <= .0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - .055f) * 255));
}

void process_event(void* o, void* f, void* p) {
    auto called = text_of(at<Name>(f, 0x18));
    auto bit = [&](uint8_t mask, bool on) { at<uint8_t>(o, o_bits) = static_cast<uint8_t>((at<uint8_t>(o, o_bits) & ~mask) | (on ? mask : 0)); };
    if (called == "SetIntensity")
        at<float>(o, o_intensity) = at<float>(p, 0);
    else if (called == "SetTemperature")
        at<float>(o, o_temperature) = at<float>(p, 0);
    else if (called == "SetSpecularScale")
        at<float>(o, o_specular) = at<float>(p, 0);
    else if (called == "SetUseTemperature")
        bit(bit_use_temperature, at<uint8_t>(p, 0) & 1);
    else if (called == "SetVisibility") {
        bit(bit_visible, at<uint8_t>(p, 0) & 1);
        ++rebuilds;
    } else if (called == "SetLightColor") {
        bool srgb = at<uint8_t>(p, 16) & 1;
        for (int i = 0; i < 3; ++i) {
            float v = at<float>(p, 4 * static_cast<size_t>(i));
            at<uint8_t>(o, o_color + 2 - static_cast<size_t>(i)) = srgb ? to_srgb(v) : static_cast<uint8_t>(std::lround(v * 255));
        }
    } else
        check(false, "função inesperada: " + called);
}

void *light_class, *level;

void build_engine(bool with_specular_function) {
    name_pool = allocate(0x10 + 8 * 8);
    name_block = allocate(1 << 17);
    at<uint8_t*>(name_pool, 0x10) = name_block;
    names.clear();
    name_cursor = 0;
    name("None");
    object_array = allocate(0x100);
    items = reinterpret_cast<Item*>(allocate(sizeof(Item) * 65536));
    auto chunks = allocate(8);
    at<Item*>(chunks, 0) = items;
    at<uint8_t*>(object_array, 0x10) = chunks;
    object_total = 0;
    vtable[67] = reinterpret_cast<void*>(process_event);
    auto package_class = object(nullptr, "Package", nullptr);
    auto level_class = object(nullptr, "Level", nullptr);
    // As propriedades ficam na classe de cima, como no motor.
    auto base = object(nullptr, "LightComponent", nullptr);
    light_class = object(nullptr, "DirectionalLightComponent", nullptr);
    at<void*>(light_class, 0x40) = base;
    property(base, "Intensity", "FloatProperty", 4, o_intensity);
    property(base, "LightColor", "StructProperty", 4, o_color);
    property(base, "Temperature", "FloatProperty", 4, o_temperature);
    property(base, "SpecularScale", "FloatProperty", 4, o_specular);
    property(light_class, "ViewDirToLightDirAdjustRot", "StructProperty", 12, o_angle);
    property(base, "bUseTemperature", "BoolProperty", 1, o_bits, bit_use_temperature);
    property(base, "bVisible", "BoolProperty", 1, o_bits, bit_visible);
    property(light_class, "bSBControl", "BoolProperty", 1, o_bits, bit_control);
    function(base, "SetIntensity", {{"NewIntensity", "FloatProperty", 4}});
    function(base, "SetTemperature", {{"NewTemperature", "FloatProperty", 4}});
    function(base, "SetUseTemperature", {{"bNewValue", "BoolProperty", 1}});
    if (with_specular_function)
        function(base, "SetSpecularScale", {{"NewValue", "FloatProperty", 4}});
    function(base, "SetVisibility", {{"bNewVisibility", "BoolProperty", 1}, {"bPropagateToChildren", "BoolProperty", 1}});
    function(base, "SetLightColor", {{"NewLightColor", "StructProperty", 16}, {"bSRGB", "BoolProperty", 1}});
    auto package = object(package_class, "/Game/Fase", nullptr);
    level = object(level_class, "PersistentLevel", package);
}

std::vector<void*> live;

void* make_light(const std::string& actor, uint8_t bits = bit_visible | bit_control | bit_neighbour) {
    auto o = object(light_class, "LightComponent0", object(nullptr, actor, level));
    at<float>(o, o_intensity) = .5f;
    at<float>(o, o_temperature) = 5800;
    at<float>(o, o_specular) = 1;
    at<float>(o, o_angle) = 3;
    at<float>(o, o_angle + 4) = 7;
    at<float>(o, o_angle + 8) = 11;
    uint8_t color[4] = {255, 250, 235, 255}; // B, G, R, A
    std::memcpy(static_cast<uint8_t*>(o) + o_color, color, 4);
    at<uint8_t>(o, o_bits) = bits;
    live.push_back(o);
    return o;
}

void destroy(void* o) {
    items[at<int32_t>(o, 0xC)].flags |= 1 << 29;
    std::erase(live, o);
}

std::string color_of(void* o) {
    return std::to_string(at<uint8_t>(o, o_color + 2)) + "," + std::to_string(at<uint8_t>(o, o_color + 1)) + "," +
           std::to_string(at<uint8_t>(o, o_color));
}

// ---- CPS de mentira

cps_engine engine{};
bool engine_ready = true;
cps_tick_fn tick_fn;
cps_event_fn event_fn;
cps_draw_fn draw_fn;
cps_hotkey hotkey{};
int tabs = 0, tabs_in_plugins = 0, searches = 0, errors = 0;
std::string notice, hotkey_label, page_text, config_folder, game_folder;
std::string shown; // o que o teste faz aparecer no menu, nos avisos, na tecla e no log
fs::path config_path;
std::map<std::string, float> sliders;
std::map<std::string, int> toggles;
std::string pressed;
bool pick_color = false;
float picked[3];

cps_api make_api() {
    cps_api a{};
    a.size = sizeof(a);
    a.version = CPS_API_VERSION;
    a.build = "teste";
    a.subscribe = [](cps_client, uint32_t, cps_event_fn f, void*) { event_fn = f; return 1; };
    a.on_game_tick = [](cps_client, cps_tick_fn f, void*) { tick_fn = f; return 1; };
    a.add_tab = [](cps_client, const cps_tab* t) {
        draw_fn = t->draw;
        ++tabs;
        tabs_in_plugins += t->placement == CPS_TAB_PLUGIN && !std::strcmp(t->title, "Character Light Control");
        return 1;
    };
    a.add_hotkey = [](cps_client, const cps_hotkey* h, cps_conflict*) { hotkey = *h; shown += hotkey_label = h->label; return 1; };
    a.log = [](cps_client, int level_, const char* text) {
        errors += level_ == CPS_LOG_ERROR;
        shown += text;
        std::printf("       [log %d] %s\n", level_, text);
    };
    a.notify = [](cps_client, const cps_notification* n) { shown += notice = n->text; return 1; };
    a.engine = []() -> const cps_engine* { return engine_ready ? &engine : nullptr; };
    a.config_path = [](cps_client, const char* file, char* out, uint32_t n) { return int(std::snprintf(out, n, "%s/%s", config_folder.c_str(), file) < int(n)); };
    a.folder = [](cps_client, uint32_t, char* out, uint32_t n) { return int(std::snprintf(out, n, "%s", game_folder.c_str()) < int(n)); };
    a.find_objects = [](const char* type, void** out, int capacity) {
        ++searches;
        check(!std::strcmp(type, "DirectionalLightComponent"), "busca pela classe certa");
        int n = 0;
        for (auto o : live)
            if (n < capacity)
                out[n++] = o;
        return n;
    };
    return a;
}

cps_ui make_ui() {
    cps_ui u{};
    u.size = sizeof(u);
    u.heading = u.text = u.text_dim = [](const char* t) { page_text += std::string(t) + "\n"; shown += t; };
    u.rule = [] {};
    u.button = [](const char* label) { shown += label; return int(pressed == label); };
    u.toggle = [](const char* label, int* v) {
        shown += label;
        auto it = toggles.find(label);
        if (it == toggles.end())
            return 0;
        *v = it->second;
        return 1;
    };
    u.slider = [](const char* label, float* v, float min, float max, const char*) {
        shown += label;
        page_text += std::string(label) + "=" + std::to_string(*v) + "\n";
        auto it = sliders.find(label);
        if (it == sliders.end())
            return 0;
        check(it->second >= min && it->second <= max, std::string("limites de ") + label);
        *v = it->second;
        return 1;
    };
    u.color = [](const char* label, float* c) {
        shown += label;
        if (pick_color)
            std::memcpy(c, picked, sizeof(picked));
        return int(pick_color);
    };
    return u;
}

const cps_api api = make_api();
const cps_ui ui = make_ui();

void ticks(float seconds) {
    for (float t = 0; t < seconds; t += 1 / 60.f)
        tick_fn(nullptr, 1 / 60.f);
}

void event(uint32_t type) {
    cps_event e{sizeof(e), type, "", "", "{}"};
    event_fn(nullptr, &e);
}

void page() {
    page_text.clear();
    draw_fn(nullptr, &ui, nullptr);
    sliders.clear();
    toggles.clear();
    pressed.clear();
    pick_color = false;
}

struct Plugin {
    HMODULE dll;
    int loaded = 0;

    explicit Plugin(const fs::path& path) : dll(LoadLibraryW(path.c_str())) {
        tabs = tabs_in_plugins = 0;
        auto load = reinterpret_cast<cps_plugin_load_fn>(reinterpret_cast<void*>(GetProcAddress(dll, CPS_PLUGIN_LOAD)));
        cps_plugin info{sizeof(info), 7, "character_light", "1.0.0", "", config_folder.c_str(), 0, 1};
        loaded = load ? load(&api, &info) : -1;
    }

    void unload() {
        reinterpret_cast<cps_plugin_unload_fn>(reinterpret_cast<void*>(GetProcAddress(dll, CPS_PLUGIN_UNLOAD)))();
        FreeLibrary(dll);
    }
};

std::string config() {
    std::ifstream in(config_path);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

void start_engine(bool with_specular_function) {
    live.clear();
    build_engine(with_specular_function);
    engine = {sizeof(engine), reinterpret_cast<uintptr_t>(object_array), reinterpret_cast<uintptr_t>(name_pool), 0,
              reinterpret_cast<uintptr_t>(&process_event), 67};
}

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    if (argc < 2)
        return 2;
    fs::path dll = argv[1];
    auto root = fs::temp_directory_path() / ("cps_light_" + std::to_string(GetCurrentProcessId()));
    config_path = root / u8"Configuração" / "settings.json"; // com acento, como pode ser a pasta de alguém
    fs::create_directories(config_path.parent_path());
    auto folder = config_path.parent_path().generic_u8string();
    config_folder.assign(folder.begin(), folder.end());
    game_folder = root.generic_string();

    std::puts("Sem o motor, o plugin se recusa");
    start_engine(true);
    engine_ready = false;
    {
        Plugin p(dll);
        check(p.loaded == 0, "carregar devolve 0");
        FreeLibrary(p.dll);
    }
    engine_ready = true;
    errors = 0;

    std::puts("Fase sem a luz, depois com ela");
    Plugin p(dll);
    check(p.loaded == 1 && hotkey.key == 0x78 && !hotkey.modifiers, "carregou, com o F9");
    check(tabs == 1 && tabs_in_plugins == 1, "a única página fica em Plugins e se chama Character Light Control");
    auto sun = make_light("Sun_Main");
    ticks(10);
    check(searches >= 3 && searches <= 5, "procura a cada 3 segundos, não a cada quadro");
    page();
    check(page_text.find("doesn't have EVE's light yet") != std::string::npos, "a página diz que não há luz");
    check(page_text.find("UE4SS") == std::string::npos, "sem aviso do script, que não está instalado");
    auto a = make_light("CharacterLight_Main");
    event(CPS_EVENT_PLAYER_SPAWNED);
    ticks(1.5f);
    check(same(at<float>(a, o_intensity), .5f) && same(at<float>(a, o_temperature), 6500), "brilho e temperatura padrão");
    check((at<uint8_t>(a, o_bits) & (bit_control | bit_use_temperature | bit_visible | bit_neighbour)) ==
              (bit_use_temperature | bit_visible | bit_neighbour),
          "tira o controle do jogo sem tocar no bit vizinho");
    check(color_of(a) == "235,250,255" && same(at<float>(a, o_angle), 3), "cor e ângulo do jogo intactos");
    check(rebuilds == 2, "a luz foi refeita uma vez");
    check(same(at<float>(sun, o_temperature), 5800) && (at<uint8_t>(sun, o_bits) & bit_control), "as outras luzes não mudam");
    searches = 0;
    ticks(60);
    check(searches == 0, "com a luz achada, não procura mais");

    std::puts("F9");
    hotkey.fn(nullptr);
    ticks(.1f);
    check(same(at<float>(a, o_intensity), 0) && notice == "Light off", "desliga e avisa");
    hotkey.fn(nullptr);
    ticks(.1f);
    check(same(at<float>(a, o_intensity), .5f) && notice == "Light on", "liga de novo no mesmo brilho");

    std::puts("Página");
    sliders = {{"Brightness", 1.25f}, {"Specular", 2}, {"Temperature (K)", 7500}, {"Vertical", -10}, {"Horizontal", 25}};
    toggles = {{"Use custom color", 1}};
    pick_color = true;
    picked[0] = .5f, picked[1] = .625f, picked[2] = 1;
    page();
    ticks(.1f);
    check(same(at<float>(a, o_intensity), 1.25f) && same(at<float>(a, o_specular), 2) && same(at<float>(a, o_temperature), 7500),
          "brilho, reflexo e temperatura");
    check(same(at<float>(a, o_angle), -7) && same(at<float>(a, o_angle + 4), 32) && same(at<float>(a, o_angle + 8), 11),
          "ângulo somado ao do jogo");
    check(color_of(a) == "128,159,255", "a cor é exatamente a escolhida: " + color_of(a));
    check(config().find("7500") == std::string::npos, "ainda não gravou");
    ticks(1.2f);
    check(config().find("7500") != std::string::npos, "grava 1 segundo depois");
    int before = rebuilds;
    page();
    ticks(1);
    check(rebuilds == before, "abrir a página sem mexer não muda nada");
    toggles = {{"Use custom color", 0}};
    page();
    ticks(.1f);
    check(color_of(a) == "235,250,255", "sem a cor, volta a do jogo: " + color_of(a));

    std::puts("Troca de fase");
    destroy(a);
    ticks(1.5f);
    page();
    check(page_text.find("doesn't have EVE's light yet") != std::string::npos, "percebe que a luz sumiu");
    auto b = make_light("CharacterLight_Main");
    const Block original(static_cast<uint8_t*>(b), static_cast<uint8_t*>(b) + light_size);
    ticks(3.5f);
    check(same(at<float>(b, o_intensity), 1.25f) && same(at<float>(b, o_angle), -7), "a luz nova recebe os ajustes");
    auto c = make_light("CharacterLight_Sala2");
    event(CPS_EVENT_MENU_OPENED);
    ticks(.1f);
    check(same(at<float>(c, o_intensity), 1.25f), "abrir o menu acha uma segunda luz");

    std::puts("Brilho 0 e padrão");
    sliders = {{"Brightness", 0}};
    page();
    hotkey.fn(nullptr);
    hotkey.fn(nullptr);
    check(notice == "Light on, but brightness is 0", "o F9 avisa que o brilho está em 0");
    hotkey.fn(nullptr);
    pressed = "Reset to defaults";
    page();
    ticks(1.2f);
    check(same(at<float>(b, o_temperature), 6500) && same(at<float>(b, o_angle), 3) && same(at<float>(b, o_specular), 1),
          "volta tudo ao padrão");
    check(same(at<float>(b, o_intensity), 0) && config().find("\"enabled\": false") != std::string::npos &&
              config().find("\"intensity\": 0.5") != std::string::npos,
          "mas continua desligada, como estava");

    std::puts("Descarregar");
    sliders = {{"Brightness", 2}, {"Specular", 4}, {"Temperature (K)", 9000}, {"Vertical", 20}, {"Horizontal", -30}};
    toggles = {{"Light on", 1}, {"Use custom color", 1}};
    pick_color = true;
    page();
    ticks(.1f);
    check(same(at<float>(b, o_intensity), 2) && same(at<float>(b, o_specular), 4) && same(at<float>(b, o_angle), 23) &&
              color_of(b) != "235,250,255",
          "todos os ajustes mudaram antes de descarregar");
    p.unload();
    // A memória inteira: um ajuste novo que não for devolvido aparece aqui.
    check(!std::memcmp(b, original.data(), light_size), "a luz volta a ser a do jogo");
    check(config().find("9000") != std::string::npos, "a mudança que faltava gravar foi gravada");

    std::puts("Abrir de novo, com o script do UE4SS ligado e um motor sem SetSpecularScale");
    fs::create_directories(root / "ue4ss/Mods/CharacterLightControl");
    std::ofstream(root / "ue4ss/Mods/CharacterLightControl/enabled.txt");
    start_engine(false);
    auto d = make_light("CharacterLight_Main", bit_visible);
    Plugin q(dll);
    ticks(.1f);
    check(same(at<float>(d, o_temperature), 9000) && same(at<float>(d, o_intensity), 2), "lembra os ajustes");
    sliders = {{"Specular", 3}};
    before = rebuilds;
    page();
    check(page_text.find("Turn off the script") != std::string::npos, "avisa do script ligado");
    ticks(.1f);
    check(same(at<float>(d, o_specular), 3) && rebuilds == before + 2, "sem a função, escreve na propriedade e refaz a luz");
    q.unload();

    check(errors == 0, "nenhum erro no log até aqui");

    std::puts("Configuração estragada ou fora dos limites");
    std::ofstream(config_path) << "{ quebrado";
    start_engine(true);
    auto e = make_light("CharacterLight_Main");
    Plugin r(dll);
    ticks(.1f);
    check(r.loaded == 1 && same(at<float>(e, o_temperature), 6500), "arquivo quebrado: usa o padrão");
    r.unload();
    std::ofstream(config_path) << R"({"intensity": 999, "temperature": "x", "pitch": -500, "color": [1]})";
    start_engine(true);
    auto f = make_light("CharacterLight_Main");
    Plugin s(dll);
    ticks(.1f);
    check(same(at<float>(f, o_intensity), 10) && same(at<float>(f, o_temperature), 6500) && same(at<float>(f, o_angle), -86),
          "valores absurdos ficam no limite");
    s.unload();

    std::puts("Configuração gravada pela versão 1.0.0");
    // Não mude este texto: é o que está no computador de quem já usa o plugin.
    std::ofstream(config_path) << R"({"color": [0.5, 0.625, 1.0], "enabled": true, "intensity": 1.25, "pitch": -10.0,
        "specular": 2.0, "temperature": 7500.0, "tint": true, "yaw": 25.0})";
    start_engine(true);
    auto g = make_light("CharacterLight_Main");
    Plugin u(dll);
    ticks(.1f);
    check(same(at<float>(g, o_intensity), 1.25f) && same(at<float>(g, o_specular), 2) && same(at<float>(g, o_temperature), 7500) &&
              same(at<float>(g, o_angle), -7) && same(at<float>(g, o_angle + 4), 32) && color_of(g) == "128,159,255",
          "os ajustes de quem já usava a 1.0.0 continuam valendo");
    hotkey.fn(nullptr);
    u.unload();
    std::ofstream(config_path) << R"({"enabled": false, "intensity": 1.25})";
    start_engine(true);
    auto h = make_light("CharacterLight_Main");
    Plugin v(dll);
    ticks(.1f);
    check(same(at<float>(h, o_intensity), 0), "quem deixou a luz desligada continua com ela desligada");
    v.unload();

    check(hotkey_label == "Turn the light on or off", "o nome da tecla é em inglês");
    check(std::ranges::none_of(shown, [](char ch) { return static_cast<unsigned char>(ch) > 127; }),
          "nenhum acento no que apareceu no menu, nos avisos, na tecla e no log, que são em inglês");

    fs::remove_all(root);
    std::printf("\n%d de %d conferências passaram\n", checks - failures, checks);
    return failures ? 1 : 0;
}
