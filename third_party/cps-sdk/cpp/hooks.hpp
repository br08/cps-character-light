#pragma once
// C++ helpers for scan() and hook() in cps_api.h; header only.
#include <cps_api.h>
#include <cstdint>

namespace cps {
// A chained native hook. Fn is the target's exact signature; the detour calls on through next().
template <class Fn> class NativeHook {
public:
    bool install(const cps_api* api, cps_client self, void* target, Fn detour) {
        if (id || !api || !target)
            return false;
        id = api->hook(self, target, reinterpret_cast<void*>(detour), &slot);
        return id != 0;
    }

    void remove(const cps_api* api, cps_client self) {
        if (id && api)
            api->unhook(self, id);
        id = 0;
    }

    // Valid once installed, also after remove() for a detour that is still running.
    Fn next() const {
        return reinterpret_cast<Fn>(*slot);
    }

    bool installed() const {
        return id != 0;
    }

private:
    void* const* slot = nullptr;
    uint32_t id = 0;
};

// A unique match in the game exe, optionally the target of a rel32 operand at offset.
inline uintptr_t scan_unique(const cps_api* api, cps_client self, const char* pattern, int32_t offset = 0,
                             uint32_t rip_disp = 0, uint32_t rip_length = 0) {
    cps_scan o{};
    o.size = sizeof(o);
    o.flags = CPS_SCAN_UNIQUE | (rip_length ? CPS_SCAN_RIP : 0u);
    o.offset = offset;
    o.rip_disp = rip_disp;
    o.rip_length = rip_length;
    return api ? api->scan(self, pattern, &o) : 0;
}
} // namespace cps
