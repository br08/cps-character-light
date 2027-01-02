#pragma once
#include <cps_api.h>
#include <memory>
#include <string>

namespace cps::game {
// All methods run on the game thread. A source owns only its simulated input and
// temporary walking settings; it must leave other input and player states alone.
class WalkingSource {
public:
    virtual ~WalkingSource() = default;
    virtual bool begin(std::string& reason) = 0;
    virtual bool update(std::string& reason) = 0;
    virtual void release() = 0;
    virtual bool stationary() = 0;
    virtual void restore() = 0;
};

// Drives a timed walk, then leaves walking settings in place through natural
// deceleration. finish() releases and restores immediately during plugin unload.
class WalkingSession {
public:
    explicit WalkingSession(WalkingSource& source) : source(source) {}

    bool start(float seconds);
    void tick(float seconds);
    void stop(const std::string& reason = "Stopped");
    void finish();

    bool active() const {
        return walking;
    }

    bool busy() const {
        return walking || settling;
    }

    float remaining() const {
        return time_left;
    }

    const std::string& status() const {
        return message;
    }

private:
    WalkingSource& source;
    bool walking = false, settling = false;
    float time_left = 0, settle_time = 0;
    std::string message = "Ready";
};

// Stellar Blade implementation. Uses the configured forward keyboard binding in
// UPlayerInput, native walking flags and the normal gameplay animation blueprint.
// This supplies locomotion input, not a foot-lock or stride-warping solver.
// Call finish() on the session before destroying this source or unloading a DLL.
class WalkingInput final : public WalkingSource {
public:
    WalkingInput(const cps_api*, cps_client);
    ~WalkingInput();
    WalkingInput(const WalkingInput&) = delete;
    WalkingInput& operator=(const WalkingInput&) = delete;
    bool begin(std::string& reason) override;
    bool update(std::string& reason) override;
    void release() override;
    bool stationary() override;
    void restore() override;
    float walk_speed() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace cps::game
