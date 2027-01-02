#include "engine.hpp"
#include "../cps_log.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <deque>
#include <map>

namespace cps::game {
namespace {
ue::Weak engine_cache, gameplay_cache, system_cache, widgets_cache, character_cache, user_widget_cache;
std::unordered_map<std::string, ue::Weak> assets;
std::deque<std::string> asset_order;
size_t loads = 0;
std::map<std::pair<const void*, std::string>, ue::Weak> added_components, game_eyewear;

UObject* cached(ue::Weak& weak, const char* path) {
    if (auto o = weak.get())
        return o;
    auto o = ue::find(path);
    weak = ue::Weak(o);
    return o;
}

UObject* engine() {
    if (auto o = engine_cache.get())
        return o;
    auto base = ue::find_class("/Script/Engine.GameEngine");
    if (!base)
        return nullptr;
    for (int32_t i = 0, n = ue::object_count(); i < n; ++i) {
        auto o = ue::object_at(i);
        if (o && !ue::is_default(o) && ue::is_a(o, base) && ue::alive(o)) {
            engine_cache = ue::Weak(o);
            return o;
        }
    }
    return nullptr;
}

// Exact names: a prefix would also match each companion's "_Seq" cutscene double.
const char* const kind_classes[] = {"CH_P_EVE_01_Blueprint_C", "CH_NPC_Adam_01_Blueprint_C", "CH_NPC_01_Blueprint_C",
                                    "CH_Drone_BP_C"};

int classify_class(const UObject* c) {
    for (auto s = reinterpret_cast<const ue::UStruct*>(c); s; s = ue::super_of(s)) {
        auto n = ue::name(reinterpret_cast<const UObject*>(s));
        for (int k = 0; k < 4; ++k)
            if (n == kind_classes[k])
                return k;
    }
    return -1;
}
} // namespace

const Statics& statics() {
    static Statics s;
    s.gameplay = cached(gameplay_cache, "/Script/Engine.Default__GameplayStatics");
    s.system = cached(system_cache, "/Script/Engine.Default__KismetSystemLibrary");
    s.widgets = cached(widgets_cache, "/Script/UMG.Default__WidgetBlueprintLibrary");
    return s;
}

UObject* player_controller() {
    auto gi = ue::get_object(engine(), "GameInstance");
    if (!gi)
        return nullptr;
    auto players = ue::get<ue::TArray<UObject*>>(gi, "LocalPlayers");
    if (!players || players->num < 1 || !players->data[0])
        return nullptr;
    auto pc = ue::get_object(players->data[0], "PlayerController");
    return ue::alive(pc) ? pc : nullptr;
}

UObject* player_pawn() {
    auto pawn = ue::get_object(player_controller(), "Pawn");
    return ue::alive(pawn) ? pawn : nullptr;
}

UObject* world_context() {
    if (auto p = player_pawn())
        return p;
    return player_controller();
}

void console_command(const std::string& command) {
    ue::Text text(command);
    ue::Call(statics().system, "ExecuteConsoleCommand")
        .arg("WorldContextObject", world_context())
        .arg<ue::FString>("Command", text.view())
        .arg<UObject*>("SpecificPlayer", player_controller())
        .run();
}

float configured_near_clip() {
    auto p = ue::get<float>(engine(), "NearClipPlane");
    return p && *p > 0 ? *p : 10.f;
}

void* struct_member(UObject* object, std::string_view property, const char* struct_path, std::string_view member,
                    const ue::FProperty** found) {
    if (!object)
        return nullptr;
    auto outer = ue::find_property(reinterpret_cast<const ue::UStruct*>(ue::class_of(object)), property);
    auto type = reinterpret_cast<const ue::UStruct*>(ue::find(struct_path));
    auto inner = outer && type ? ue::find_property(type, member) : nullptr;
    if (!inner)
        return nullptr;
    if (found)
        *found = inner;
    return reinterpret_cast<uint8_t*>(object) + ue::property_offset(outer) + ue::property_offset(inner);
}

ue::FTransform to_ue(const math::Xform& x) {
    ue::FTransform t;
    t.rotation = {x.rotation.x, x.rotation.y, x.rotation.z, x.rotation.w};
    t.translation = {x.translation.x, x.translation.y, x.translation.z};
    t.scale = {x.scale.x, x.scale.y, x.scale.z};
    return t;
}

math::Vec3 actor_location(UObject* actor) {
    ue::Call c(actor, "K2_GetActorLocation");
    return c.run() ? to_vec(c.ret<ue::FVector>()) : math::Vec3{};
}

math::Rot actor_rotation(UObject* actor) {
    ue::Call c(actor, "K2_GetActorRotation");
    return c.run() ? to_rot(c.ret<ue::FRotator>()) : math::Rot{};
}

float real_time() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
}

int character_kind(UObject* actor) {
    return actor ? classify_class(reinterpret_cast<UObject*>(ue::class_of(actor))) : -1;
}

UObject* Characters::get(int kind) {
    if (kind < 0 || kind > 3)
        return nullptr;
    auto pawn = player_pawn();
    // Other EVE actors are cutscene stand-ins or a co-op partner's puppet.
    if (kind == 0)
        return pawn && character_kind(pawn) == 0 ? pawn : nullptr;
    // Hidden companion instances are parked or streaming out.
    UObject* best = nullptr;
    float best_distance = 1e30f;
    auto origin = pawn ? actor_location(pawn) : math::Vec3{};
    auto& list = cache[static_cast<size_t>(kind)];
    std::erase_if(list, [](const ue::Weak& w) { return !w.get(); });
    // One that isn't known yet is looked up now, at most once a second.
    if (list.empty() && real_time() - refreshed >= 1.f)
        scan();
    for (auto& w : list) {
        auto o = w.get();
        if (!o)
            continue;
        float d = pawn ? math::length(actor_location(o) - origin) : 0;
        if (ue::get_bool(o, "bHidden"))
            d += 1e9f;
        if (d < best_distance) {
            best = o;
            best_distance = d;
        }
    }
    return best;
}

std::array<int, 4> Characters::counts() {
    std::array<int, 4> out{};
    for (int k = 0; k < 4; ++k) {
        auto& list = cache[static_cast<size_t>(k)];
        std::erase_if(list, [](const ue::Weak& w) { return !w.get(); });
        out[static_cast<size_t>(k)] = static_cast<int>(list.size());
    }
    if (auto pawn = player_pawn(); pawn && character_kind(pawn) == 0 && out[0] == 0)
        out[0] = 1;
    return out;
}

void Characters::visit(UObject* o) {
    if (!o || !ue::alive(o))
        return;
    auto c = reinterpret_cast<const void*>(ue::class_of(o));
    auto it = class_kinds.find(c);
    if (it == class_kinds.end())
        it = class_kinds.emplace(c, classify_class(reinterpret_cast<const UObject*>(c))).first;
    if (it->second < 0)
        return;
    if (ue::path(o).find("/Game/Lobby/") != std::string::npos)
        return;
    auto& list = cache[static_cast<size_t>(it->second)];
    if (list.size() < 8)
        list.emplace_back(o);
}

void Characters::update(float interval) {
    if (real_time() - refreshed >= interval)
        scan();
}

void Characters::scan() {
    refreshed = real_time();
    ++passes;
    for (auto& c : cache)
        c.clear();
    // Every companion is an SBCharacter; the engine finds those through its class hash, not a walk of every object.
    auto base = cached(character_cache, "/Script/SB.SBCharacter");
    auto world = world_context();
    if (!base || !world)
        return;
    ue::Call all(statics().gameplay, "GetAllActorsOfClass");
    all.arg("WorldContextObject", world).arg<UObject*>("ActorClass", base);
    if (!all.run())
        return;
    auto actors = all.out<ue::TArray<UObject*>>("OutActors");
    for (auto a : actors)
        visit(a);
    ue::free_memory(actors.data);
}

void Characters::refresh_hud() {
    hud_refreshed = real_time();
    hud.clear();
    if (hud_name.none())
        hud_name = ue::make_name("WB_MainHUD_Master_C");
    // Once a HUD is found its class narrows the lookup; until then every user widget is checked.
    auto type = hud_class.get();
    if (!type)
        type = cached(user_widget_cache, "/Script/UMG.UserWidget");
    auto world = world_context();
    if (!type || !world)
        return;
    ue::Call all(statics().widgets, "GetAllWidgetsOfClass");
    all.arg("WorldContextObject", world).arg<UObject*>("WidgetClass", type).arg("TopLevelOnly", false);
    if (!all.run())
        return;
    auto widgets = all.out<ue::TArray<UObject*>>("FoundWidgets");
    for (auto w : widgets) {
        if (!w || !ue::alive(w))
            continue;
        auto c = reinterpret_cast<UObject*>(ue::class_of(w));
        if (ue::name_of(c) != hud_name)
            continue;
        hud_class = ue::Weak(c);
        if (hud.size() < 4)
            hud.emplace_back(w);
    }
    ue::free_memory(widgets.data);
}

std::vector<UObject*> Characters::hud_widgets() {
    if (real_time() - hud_refreshed >= 2.f)
        refresh_hud();
    std::vector<UObject*> out;
    for (auto& w : hud)
        if (auto o = w.get())
            out.push_back(o);
    return out;
}

namespace {
int slot_index(const std::string& slot, SlotUse use) {
    if (use == SlotUse::animation)
        return slot == "Face" ? 1 : 0;
    // ESBSkelMeshSlot; "Eyes" go on Accessory2 as in the original CNS.
    static const std::map<std::string, int> slots = {{"Body", 0},          {"Face", 1},   {"Hair", 2}, {"PonyTail", 3},
                                                     {"PonyTailShort", 4}, {"Weapon", 5}, {"Ears", 9}, {"Eyes", 10}};
    auto it = slots.find(slot);
    return it == slots.end() ? -1 : it->second;
}

UObject* slot_component(UObject* actor, int index) {
    ue::Call c(actor, "GetSBSkeletalMeshComponent");
    c.arg<uint8_t>("Slot", static_cast<uint8_t>(index));
    return c.run() ? c.ret<UObject*>() : nullptr;
}

bool attach(UObject* child, UObject* parent) {
    ue::Call c(child, "K2_AttachToComponent");
    c.arg("Parent", parent)
        .arg<ue::FName>("SocketName", {})
        .arg<uint8_t>("LocationRule", 2)
        .arg<uint8_t>("RotationRule", 2)
        .arg<uint8_t>("ScaleRule", 2)
        .arg("bWeldSimulatedBodies", false);
    return c.run();
}
} // namespace

// Equipped game glasses: Accessory2, else any part of the character showing a game glasses mesh.
UObject* equipped_eyewear(UObject* actor) {
    if (auto c = slot_component(actor, 10); ue::alive(c))
        return c;
    auto cls = ue::find_class("/Script/Engine.SkeletalMeshComponent");
    if (!cls)
        return nullptr;
    ue::Call parts(actor, "K2_GetComponentsByClass");
    parts.arg<UObject*>("ComponentClass", reinterpret_cast<UObject*>(cls));
    if (!parts.run())
        return nullptr;
    auto spare = added_components.find({actor, "Eyes"});
    for (auto c : parts.ret<ue::TArray<UObject*>>()) {
        auto mesh = ue::alive(c) ? ue::get_object(c, "SkeletalMesh") : nullptr;
        bool ours = spare != added_components.end() && spare->second.get() == c;
        if (mesh && !ours && ue::path(mesh).find("/00_ACC/ACC_GLA") != std::string::npos)
            return c;
    }
    return nullptr;
}

UObject* mesh_component(UObject* actor, const std::string& slot, SlotUse use, bool create, std::string& error) {
    if (!actor) {
        error = "Character is not available";
        return nullptr;
    }
    // With game glasses on, eyewear replaces them there, as the original CNS did; a spare CNS added goes.
    if (slot == "Eyes" && use == SlotUse::wardrobe) {
        auto known = game_eyewear.find({actor, slot});
        auto game = known != game_eyewear.end() && known->second.get() ? known->second.get() : equipped_eyewear(actor);
        if (game) {
            game_eyewear[{actor, slot}] = ue::Weak(game);
            if (auto it = added_components.find({actor, slot}); it != added_components.end()) {
                if (auto spare = it->second.get())
                    ue::Call(spare, "K2_DestroyComponent").arg("Object", spare).run();
                added_components.erase(it);
            }
            return game;
        }
    }
    if (auto it = added_components.find({actor, slot}); it != added_components.end())
        if (auto o = it->second.get())
            return o;
    int index = slot_index(slot, use);
    if (index >= 0)
        if (auto c = slot_component(actor, index); ue::alive(c))
            return c;
    static const std::map<std::string, std::vector<const char*>> fields = {{"Body", {"Mesh"}},
                                                                           {"Hair", {"Hair", "SBHair"}},
                                                                           {"Face", {"Face", "Mesh_Face"}},
                                                                           {"Ears", {"Ears", "SBAccSlot1"}},
                                                                           {"Weapon", {"Weapon", "Mesh_Weapon"}},
                                                                           {"PonyTail", {"PonyTail", "SBPonytail"}},
                                                                           {"PonyTailShort", {"SBPonytailShort"}}};
    if (auto it = fields.find(slot); it != fields.end())
        for (auto field : it->second)
            if (auto c = ue::get_object(actor, field); ue::alive(c))
                return c;
    if (create && slot == "Eyes") {
        auto component = add_component(actor, "/Script/Engine.SkeletalMeshComponent", error);
        if (!component)
            return nullptr;
        auto parent = slot_component(actor, 1);
        if (!ue::alive(parent))
            parent = slot_component(actor, 0);
        if (!ue::alive(parent)) {
            error = "The character has no mesh to attach custom eyes to";
            return nullptr;
        }
        attach(component, parent);
        ue::Call(component, "SetMasterPoseComponent")
            .arg("NewMasterBoneComponent", parent)
            .arg("bForceUpdate", true)
            .run();
        added_components[{actor, slot}] = ue::Weak(component);
        return component;
    }
    error = "No " + slot + " mesh exists on this character";
    return nullptr;
}

std::vector<UObject*> skeletal_components(UObject* actor) {
    std::vector<UObject*> out;
    auto add = [&](UObject* c) {
        if (ue::alive(c) && std::find(out.begin(), out.end(), c) == out.end())
            out.push_back(c);
    };
    for (int i = 0; i < 16; ++i)
        add(slot_component(actor, i));
    for (auto& [key, weak] : added_components)
        if (key.first == actor)
            add(weak.get());
    if (auto cls = ue::find_class("/Script/Engine.SkeletalMeshComponent")) {
        ue::Call c(actor, "K2_GetComponentsByClass");
        c.arg<UObject*>("ComponentClass", reinterpret_cast<UObject*>(cls));
        if (c.run()) {
            auto list = c.ret<ue::TArray<UObject*>>();
            for (auto o : list)
                add(o);
        }
    }
    return out;
}

namespace {
UObject* load_once(const std::string& path, std::string& error) {
    UObject* value = ue::find(path);
    auto system = statics().system;
    if (!value && system) {
        ue::Text text(path);
        bool is_class = path.ends_with("_C");
        ue::Call make(system, is_class ? "MakeSoftClassPath" : "MakeSoftObjectPath");
        make.arg<ue::FString>("PathString", text.view());
        if (make.run()) {
            auto soft_path = make.out_bytes("ReturnValue");
            ue::Call convert(system, is_class ? "Conv_SoftClassPathToSoftClassRef" : "Conv_SoftObjPathToSoftObjRef");
            convert.arg_bytes(is_class ? "SoftClassPath" : "SoftObjectPath", soft_path);
            if (convert.run()) {
                ue::Call load(system, is_class ? "LoadClassAsset_Blocking" : "LoadAsset_Blocking");
                load.arg_bytes(is_class ? "AssetClass" : "Asset", convert.out_bytes("ReturnValue"));
                if (load.run())
                    value = load.ret<UObject*>();
                else
                    error = load.error();
            } else
                error = convert.error();
        } else
            error = make.error();
        ++loads;
    }
    return value;
}
} // namespace

bool asset_path(std::string_view path) {
    auto end = path.find('/', 1);
    if (path.size() < 4 || path[0] != '/' || end == std::string_view::npos || end == 1 || end + 1 >= path.size())
        return false;
    return std::all_of(path.begin() + 1, path.begin() + static_cast<ptrdiff_t>(end),
                       [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-'; });
}

UObject* load_asset(const std::string& path, std::string& error) {
    if (!asset_path(path)) {
        error = "Invalid Unreal asset path: " + path;
        return nullptr;
    }
    if (auto it = assets.find(path); it != assets.end())
        if (auto o = it->second.get())
            return o;
    UObject* value = load_once(path, error);
    // Packs name Blueprints by asset ("X.X"); a cooked game only has the class ("X.X_C").
    if (!value && !path.ends_with("_C") && path.find('.') != std::string::npos) {
        std::string ignored;
        value = load_once(path + "_C", ignored);
    }
    if (!value) {
        if (error.empty())
            error = "Asset not found in mounted packs: " + path;
        return nullptr;
    }
    assets[path] = ue::Weak(value);
    asset_order.push_back(path);
    while (asset_order.size() > 256) {
        assets.erase(asset_order.front());
        asset_order.pop_front();
    }
    return value;
}

size_t asset_loads() {
    return loads;
}

namespace {
struct InputKey {
    ue::FName name;
    uint8_t details[16]{};
};

static_assert(sizeof(InputKey) == 0x18);
} // namespace

bool key_down(UObject* pc, const char* key) {
    ue::Call c(pc, "IsInputKeyDown");
    c.arg("Key", InputKey{ue::make_name(key)});
    return c.run() && c.out_bool("ReturnValue");
}

float key_axis(UObject* pc, const char* key) {
    ue::Call c(pc, "GetInputAnalogKeyState");
    c.arg("Key", InputKey{ue::make_name(key)});
    return c.run() ? c.ret<float>() : 0.f;
}

void clear_asset_cache() {
    assets.clear();
    asset_order.clear();
    added_components.clear();
    game_eyewear.clear();
}

bool added_component(UObject* component) {
    return component && std::ranges::any_of(added_components, [&](auto& c) { return c.second.get() == component; });
}

UObject* spawn_actor(const char* class_path, const math::Vec3& location, const math::Rot& rotation,
                     std::string& error) {
    auto cls = ue::find_class(class_path);
    if (!cls) {
        error = std::string("Class unavailable: ") + class_path;
        return nullptr;
    }
    auto gameplay = statics().gameplay;
    auto context = world_context();
    if (!gameplay || !context) {
        error = "The world is not ready";
        return nullptr;
    }
    math::Xform x;
    x.rotation = math::to_quat(rotation);
    x.translation = location;
    auto t = to_ue(x);
    ue::Call begin(gameplay, "BeginDeferredActorSpawnFromClass");
    begin.arg("WorldContextObject", context)
        .arg<UObject*>("ActorClass", reinterpret_cast<UObject*>(cls))
        .arg("SpawnTransform", t)
        .arg<uint8_t>("CollisionHandlingOverride", 1)
        .arg<UObject*>("Owner", nullptr);
    if (!begin.run() || !begin.ret<UObject*>()) {
        error = begin.error().empty() ? "The actor could not be spawned" : begin.error();
        return nullptr;
    }
    ue::Call finish(gameplay, "FinishSpawningActor");
    finish.arg("Actor", begin.ret<UObject*>()).arg("SpawnTransform", t);
    if (!finish.run() || !finish.ret<UObject*>()) {
        error = "The actor could not finish spawning";
        return nullptr;
    }
    return finish.ret<UObject*>();
}

void destroy_actor(UObject* actor) {
    if (ue::alive(actor))
        ue::Call(actor, "K2_DestroyActor").run();
}

UObject* add_component(UObject* actor, const char* class_path, std::string& error) {
    auto cls = ue::find_class(class_path);
    if (!cls) {
        error = std::string("Class unavailable: ") + class_path;
        return nullptr;
    }
    ue::Call c(actor, "AddComponentByClass");
    c.arg<UObject*>("Class", reinterpret_cast<UObject*>(cls))
        .arg("bManualAttachment", true)
        .arg("RelativeTransform", ue::FTransform{})
        .arg("bDeferredFinish", false);
    if (!c.run() || !c.ret<UObject*>()) {
        error = c.error().empty() ? "The component could not be created" : c.error();
        return nullptr;
    }
    return c.ret<UObject*>();
}
} // namespace cps::game
