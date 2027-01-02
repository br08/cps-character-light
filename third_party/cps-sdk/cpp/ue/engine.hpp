#pragma once
// Game thread only.
#include "ue.hpp"
#include "math.hpp"
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace cps::game {
using ue::UObject;

struct Statics {
    UObject* gameplay = nullptr;
    UObject* system = nullptr;
    UObject* widgets = nullptr;
};

const Statics& statics();
UObject* player_controller();
UObject* player_pawn();
UObject* world_context();
// Via ExecuteConsoleCommand, which works for cvars in Shipping.
void console_command(const std::string& command);
// UEngine::NearClipPlane in cm.
float configured_near_clip();
// Member of a reflected struct property, e.g. PostProcessSettings.MotionBlurAmount.
void* struct_member(UObject* object, std::string_view property, const char* struct_path, std::string_view member,
                    const ue::FProperty** found = nullptr);

inline math::Vec3 to_vec(const ue::FVector& v) {
    return {v.x, v.y, v.z};
}

inline ue::FVector to_ue(const math::Vec3& v) {
    return {v.x, v.y, v.z};
}

inline math::Rot to_rot(const ue::FRotator& r) {
    return {r.pitch, r.yaw, r.roll};
}

inline ue::FRotator to_ue(const math::Rot& r) {
    return {r.pitch, r.yaw, r.roll};
}

ue::FTransform to_ue(const math::Xform&);
math::Vec3 actor_location(UObject* actor);
math::Rot actor_rotation(UObject* actor);
float real_time();
int character_kind(UObject* actor);

// Companions and the HUD come from the engine's per-class lookups (GetAllActorsOfClass, GetAllWidgetsOfClass),
// refreshed on an interval or when one is asked for and not known yet.
class Characters {
    std::array<std::vector<ue::Weak>, 4> cache;
    std::unordered_map<const void*, int> class_kinds;
    std::vector<ue::Weak> hud;
    ue::Weak hud_class;
    ue::FName hud_name;
    float refreshed = -1e9f, hud_refreshed = -1e9f;
    void visit(UObject*);
    void refresh_hud();

public:
    UObject* get(int kind);
    // WB_MainHUD_Master roots, looked up again every two seconds while they are asked for.
    std::vector<UObject*> hud_widgets();
    std::array<int, 4> counts();
    // Looks the companions up again once the last lookup is interval seconds old.
    void update(float interval);
    void scan();

    void clear() {
        for (auto& c : cache)
            c.clear();
        hud.clear();
        class_kinds.clear();
        refreshed = hud_refreshed = -1e9f;
    }

    int passes = 0;
};
// "Face" means Mesh_Face (ESBSkelMeshSlot 1) for both.
enum class SlotUse {
    wardrobe,
    animation
};
UObject* mesh_component(UObject* actor, const std::string& slot, SlotUse use, bool create, std::string& error);
std::vector<UObject*> skeletal_components(UObject* actor);
// True for a part mesh_component added to a character.
bool added_component(UObject* component);
// A long package path: a mount point such as /Game, /Script or a DLC's /DLC_2, then the package.
bool asset_path(std::string_view path);
UObject* load_asset(const std::string& path, std::string& error);
// By UE key name; covers every device UE maps.
bool key_down(UObject* controller, const char* key);
float key_axis(UObject* controller, const char* key);
size_t asset_loads();
void clear_asset_cache();
UObject* spawn_actor(const char* class_path, const math::Vec3& location, const math::Rot& rotation, std::string& error);
void destroy_actor(UObject*);
UObject* add_component(UObject* actor, const char* class_path, std::string& error);
} // namespace cps::game
