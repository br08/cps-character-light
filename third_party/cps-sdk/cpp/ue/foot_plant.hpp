#pragma once
#include "math.hpp"
#include <algorithm>
#include <cmath>

namespace cps::game {
struct FootPlantSettings {
    float contact_height = 2.f;
    float lift_height = 4.f;
    float maximum_hold = .45f;
    float release_time = .12f;
    float maximum_correction = 30.f;
    float maximum_body_travel = 65.f;
    float reach_margin = 1.5f;
};

struct FootPlantSample {
    math::Vec3 foot, hip, body;
    float ground_height = 0;
    float resting_ankle_height = 0;
    float leg_length = 0;
    float seconds = 0;
    math::Vec3 forward;
};

enum class FootRelease {
    none,
    lift,
    reach,
    correction,
    travel,
    timeout,
    invalid,
    teleport,
    count
};

inline const char* foot_release_name(FootRelease reason) {
    switch (reason) {
    case FootRelease::lift:
        return "lift";
    case FootRelease::reach:
        return "reach";
    case FootRelease::correction:
        return "correction limit";
    case FootRelease::travel:
        return "body travel";
    case FootRelease::timeout:
        return "timeout";
    case FootRelease::invalid:
        return "invalid sample";
    case FootRelease::teleport:
        return "teleport";
    default:
        return "none";
    }
}

struct FootPlantResult {
    math::Vec3 anchor;
    float weight = 0;
    bool landed = false;
    FootRelease released = FootRelease::none;
    float held_seconds = 0;
};

// Consumes the uncorrected animation pose. Feeding corrected foot positions back
// into this detector would hide toe-off and keep a foot locked indefinitely.
class FootPlant {
public:
    FootPlantResult update(const FootPlantSample& sample, const FootPlantSettings& settings) {
        auto finite = [](math::Vec3 value) {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        };
        if (!std::isfinite(settings.maximum_hold) || settings.maximum_hold <= 0 ||
            !std::isfinite(settings.release_time) || settings.release_time <= 0 ||
            !std::isfinite(settings.contact_height) || settings.contact_height < 0 ||
            !std::isfinite(settings.lift_height) || settings.lift_height <= settings.contact_height ||
            !std::isfinite(settings.maximum_correction) || settings.maximum_correction <= 0 ||
            !std::isfinite(settings.maximum_body_travel) || settings.maximum_body_travel <= 0 ||
            !std::isfinite(settings.reach_margin) || settings.reach_margin < 0 || !finite(sample.foot) ||
            !finite(sample.hip) || !finite(sample.body) || !finite(sample.forward) ||
            !std::isfinite(sample.ground_height) || !std::isfinite(sample.resting_ankle_height) ||
            !std::isfinite(sample.leg_length) || sample.leg_length <= 0 || !std::isfinite(sample.seconds) ||
            sample.seconds <= 0 || sample.seconds > .15f) {
            reset();
            return {{}, 0, false, FootRelease::invalid};
        }
        float height = sample.foot.z - sample.ground_height - sample.resting_ankle_height;
        float vertical_speed = 0;
        bool moving_forward = false;
        if (previous) {
            if (math::length(sample.body - previous_body) > 80.f) {
                reset();
                return {{}, 0, false, FootRelease::teleport};
            }
            vertical_speed = (height - previous_height) / sample.seconds;
            // A low foot can still be swinging forward. Height alone previously
            // caught that foot and then snapped it back toward the next step.
            auto relative_motion = (sample.foot - sample.body) - previous_relative;
            float forward_speed = math::dot(relative_motion, sample.forward) / sample.seconds;
            moving_forward = forward_speed > 10.f;
        }
        previous = true;
        previous_body = sample.body;
        previous_relative = sample.foot - sample.body;
        previous_height = height;
        if (height > settings.lift_height)
            armed = true;

        FootRelease released = FootRelease::none;
        if (phase == Phase::planted) {
            age += sample.seconds;
            bool lifted = height > settings.lift_height || (height > settings.contact_height && vertical_speed > 20.f);
            // A nearly straight knee is still reachable. Do not end contact at
            // 99.5% extension; allow a small numerical margin beyond full length.
            if (lifted)
                released = FootRelease::lift;
            else if (math::length(anchor - sample.hip) > sample.leg_length + settings.reach_margin)
                released = FootRelease::reach;
            else if (math::length(sample.foot - anchor) > settings.maximum_correction)
                released = FootRelease::correction;
            else if (math::length(sample.body - planted_body) > settings.maximum_body_travel)
                released = FootRelease::travel;
            else if (age >= settings.maximum_hold)
                released = FootRelease::timeout;
            if (released != FootRelease::none) {
                phase = Phase::releasing;
                release_elapsed = 0;
                // A timeout must not replant the same dragging foot without a swing.
                if (!lifted)
                    armed = false;
            }
        }

        bool landed = false;
        if (phase == Phase::swing && armed && !moving_forward && height >= -8.f && height <= settings.contact_height &&
            vertical_speed <= 20.f) {
            anchor = sample.foot;
            planted_body = sample.body;
            age = 0;
            weight = 1.f;
            armed = false;
            phase = Phase::planted;
            landed = true;
        }
        if (phase == Phase::releasing) {
            release_elapsed += sample.seconds;
            float t = std::clamp(release_elapsed / settings.release_time, 0.f, 1.f);
            weight = 1.f - t * t * (3.f - 2.f * t);
            if (weight == 0)
                phase = Phase::swing;
        }
        return {anchor, weight, landed, released, age};
    }

    void reset() {
        *this = FootPlant{};
    }

private:
    enum class Phase {
        swing,
        planted,
        releasing
    };
    Phase phase = Phase::swing;
    bool armed = true, previous = false;
    float age = 0, weight = 0, previous_height = 0, release_elapsed = 0;
    math::Vec3 anchor, planted_body, previous_body, previous_relative;
};
} // namespace cps::game
