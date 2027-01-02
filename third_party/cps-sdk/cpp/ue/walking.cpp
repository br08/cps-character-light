#include "walking.hpp"
#include "engine.hpp"
#include "../cps_log.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace cps::game {
bool WalkingSession::start(float seconds) {
    if (busy())
        return false;
    if (!std::isfinite(seconds) || seconds < .5f || seconds > 10.f) {
        message = "Choose a duration from 0.5 to 10 seconds";
        return false;
    }
    bool started = false;
    try {
        started = source.begin(message);
    } catch (const std::exception& error) {
        message = error.what();
    }
    if (!started) {
        source.release();
        source.restore();
        return false;
    }
    walking = true;
    time_left = seconds;
    message = "Walking";
    return true;
}

void WalkingSession::tick(float seconds) {
    if (!std::isfinite(seconds) || seconds <= 0)
        return;
    if (walking) {
        std::string reason;
        if (!source.update(reason)) {
            stop(reason);
        } else {
            time_left = std::max(0.f, time_left - seconds);
            if (time_left == 0)
                stop("Completed");
        }
        // Give the engine a frame to process the release before restoring gait.
        return;
    }
    if (settling) {
        settle_time += seconds;
        if (source.stationary() || settle_time >= 1.f) {
            source.restore();
            settling = false;
        }
    }
}

void WalkingSession::stop(const std::string& reason) {
    if (!walking)
        return;
    source.release();
    walking = false;
    settling = true;
    settle_time = 0;
    time_left = 0;
    message = reason;
}

void WalkingSession::finish() {
    // A failed native begin may own a key before active() becomes true.
    source.release();
    source.restore();
    walking = settling = false;
    time_left = settle_time = 0;
}

namespace {
struct EngineKey {
    ue::FName name;
    void* details = nullptr;
    void* references = nullptr;
};

static_assert(sizeof(EngineKey) == 24);
using InputKey = bool (*)(UObject*, EngineKey, int32_t event, float amount, bool gamepad);
constexpr std::array walking_flags = {"bForceWalkWhenMoving", "bWalkingMode", "bWalkingWhenMoving"};

// A unique function signature measured in Stellar Blade build 1785346932.
// UPlayerInput::InputKey(FKey, EInputEvent, float, bool), not an OS key event.
constexpr auto input_key_pattern = "48 8B C4 53 57 41 56 48 81 EC 90 00 00 00 4C 8B 1A 4C 8B F2 48 89 68 08 "
                                   "48 8B D9 4C 89 60 20 48 81 C1 60 02 00 00 45 0F B7 D3 4C 89 78 D8";

bool forward_key(ue::FName& result) {
    auto library = ue::find("/Script/SB.Default__SBBlueprintLibrary");
    ue::Call layout(library, "GetKeyboardType");
    if (!layout.run())
        return false;
    bool azerty = layout.ret<uint8_t>() == 1;
    auto settings = ue::find("/Script/Engine.Default__InputSettings");
    auto owner = reinterpret_cast<const ue::UStruct*>(ue::class_of(settings));
    auto property = ue::find_property(owner, "AxisMappings");
    if (!property || ue::property_type(property) != "ArrayProperty")
        return false;
    auto inner = ue::array_inner(property);
    if (!inner || ue::property_type(inner) != "StructProperty")
        return false;
    auto structure = reinterpret_cast<const ue::UStruct*>(ue::object_property_class(inner));
    auto axis = ue::find_property(structure, "AxisName");
    auto scale = ue::find_property(structure, "Scale");
    auto key = ue::find_property(structure, "Key");
    auto alternate = ue::find_property(structure, "bAZERTY");
    auto main = ue::find_property(structure, "bMainKey");
    if (!axis || !scale || !key || !alternate || !main || ue::property_size(key) != sizeof(EngineKey))
        return false;
    auto mappings = ue::get<ue::TArray<uint8_t>>(settings, "AxisMappings");
    int stride = ue::property_size(inner);
    if (!mappings || !mappings->data || mappings->num < 0 || mappings->num > 4096 || stride <= 0)
        return false;
    // Borrow the game's mappings: copying native FKey arrays would require owning
    // and destroying their shared pointers. Only the selected FName is retained.
    for (int i = 0; i < mappings->num; ++i) {
        auto row = mappings->data + static_cast<size_t>(i) * stride;
        if (ue::name(ue::at<ue::FName>(row, ue::property_offset(axis))) != "MoveForward" ||
            ue::at<float>(row, ue::property_offset(scale)) <= 0 || ue::bool_value(row, alternate) != azerty)
            continue;
        auto name = ue::at<ue::FName>(row, ue::property_offset(key));
        auto text = ue::name(name);
        if (name.none() || text.starts_with("Gamepad_") || text.starts_with("Mouse"))
            continue;
        if (result.none() || ue::bool_value(row, main))
            result = name;
        if (ue::bool_value(row, main))
            break;
    }
    return !result.none();
}
} // namespace

struct WalkingInput::Impl {
    const cps_api* api;
    cps_client client;
    ue::Weak pawn, controller, input, movement;
    InputKey key_event = nullptr;
    ue::FName key;
    std::array<bool, walking_flags.size()> original_flags{};
    float original_limit = 0, speed = 0;
    bool captured = false, pressed = false;

    bool playable(std::string& reason, bool starting) {
        cps_state state{sizeof(state)};
        if (!api->state(&state)) {
            reason = "Waiting for gameplay";
            return false;
        }
        if (state.menu_open || state.studio_camera) {
            reason = "Menu opened";
            return false;
        }
        if (!state.in_gameplay) {
            reason = state.gameplay_reason;
            return false;
        }
        if (state.animating || state.posed) {
            reason = "Stop the animation or pose preview first";
            return false;
        }
        if (starting && !state.player_idle) {
            reason = "Stand still before starting the walking test";
            return false;
        }
        auto actor = pawn.get();
        auto component = movement.get();
        auto pc = controller.get();
        auto mode = ue::get<uint8_t>(component, "MovementMode");
        if (!actor || api->character(0) != actor || !pc || player_controller() != pc ||
            ue::get_object(pc, "PlayerInput") != input.get() || !mode || (*mode != 1 && *mode != 2)) {
            reason = "Player control or grounded movement changed";
            return false;
        }
        return true;
    }

    void enforce_walk() {
        for (auto name : walking_flags)
            ue::set_bool(pawn.get(), name, true);
        if (auto limit = ue::get<float>(movement.get(), "MaxWalkSpeedLimit")) {
            *limit = speed;
            if (original_limit > 0)
                *limit = std::min(original_limit, speed);
        }
    }
};

WalkingInput::WalkingInput(const cps_api* api, cps_client client) : impl(std::make_unique<Impl>(api, client)) {}

WalkingInput::~WalkingInput() = default;

bool WalkingInput::begin(std::string& reason) {
    auto& state = *impl;
    state.pawn = ue::Weak(static_cast<UObject*>(state.api->character(0)));
    state.controller = ue::Weak(player_controller());
    state.input = ue::Weak(ue::get_object(state.controller.get(), "PlayerInput"));
    state.movement = ue::Weak(ue::get_object(state.pawn.get(), "CharacterMovement"));
    if (!state.input) {
        reason = "The game's player input is unavailable";
        return false;
    }
    if (!state.playable(reason, true))
        return false;
    auto type = reinterpret_cast<const ue::UStruct*>(ue::class_of(state.pawn.get()));
    for (size_t i = 0; i < walking_flags.size(); ++i) {
        auto property = ue::find_property(type, walking_flags[i]);
        if (!property || ue::property_type(property) != "BoolProperty") {
            reason = "The game's walking settings are unavailable";
            return false;
        }
        state.original_flags[i] = ue::bool_value(state.pawn.get(), property);
    }
    auto speed = ue::get<float>(state.movement.get(), "MaxWalkSpeedOverride");
    auto limit = ue::get<float>(state.movement.get(), "MaxWalkSpeedLimit");
    if (!speed || !limit || !std::isfinite(*speed) || *speed <= 0 || !std::isfinite(*limit)) {
        reason = "The game's walking speed is unavailable";
        return false;
    }
    state.speed = *speed;
    state.original_limit = *limit;
    state.key = {};
    if (!forward_key(state.key)) {
        reason = "No configured forward keyboard binding was found";
        return false;
    }
    if (key_down(state.controller.get(), ue::name(state.key).c_str())) {
        reason = "Release the forward button before starting";
        return false;
    }
    if (!state.key_event) {
        cps_scan scan{sizeof(scan)};
        scan.flags = CPS_SCAN_UNIQUE;
        state.key_event = reinterpret_cast<InputKey>(state.api->scan(state.client, input_key_pattern, &scan));
    }
    if (!state.key_event) {
        reason = "The game's input function could not be resolved";
        return false;
    }
    state.captured = true;
    state.enforce_walk();
    // Mark ownership before entering engine code so cleanup can release after a fault.
    state.pressed = true;
    state.key_event(state.input.get(), EngineKey{state.key}, 0, 1.f, false);
    return true;
}

bool WalkingInput::update(std::string& reason) {
    auto& state = *impl;
    if (!state.playable(reason, false))
        return false;
    if (!key_down(state.controller.get(), ue::name(state.key).c_str())) {
        reason = "Forward input released";
        return false;
    }
    state.enforce_walk();
    return true;
}

void WalkingInput::release() {
    auto& state = *impl;
    if (!state.pressed)
        return;
    try {
        if (auto input = state.input.get(); input && state.controller.get())
            state.key_event(input, EngineKey{state.key}, 1, 0.f, false);
    } catch (const std::exception& error) {
        cps::log::errorf("Walking input release failed: {}", error.what());
    }
    state.pressed = false;
}

bool WalkingInput::stationary() {
    auto value = ue::get<ue::FVector>(impl->movement.get(), "Velocity");
    // This tolerance ends cleanup after braking; it does not classify idle state.
    return !value || (std::abs(value->x) < .5f && std::abs(value->y) < .5f && std::abs(value->z) < .5f);
}

void WalkingInput::restore() {
    auto& state = *impl;
    release();
    if (!state.captured)
        return;
    if (auto pawn = state.pawn.get())
        for (size_t i = 0; i < walking_flags.size(); ++i)
            ue::set_bool(pawn, walking_flags[i], state.original_flags[i]);
    if (auto limit = ue::get<float>(state.movement.get(), "MaxWalkSpeedLimit"))
        *limit = state.original_limit;
    state.captured = false;
    state.pawn.reset();
    state.controller.reset();
    state.input.reset();
    state.movement.reset();
}

float WalkingInput::walk_speed() const {
    return impl->speed;
}
} // namespace cps::game
