#pragma once
#include "natives.h"
#include "movement.hpp"
#include <atomic>
#include <cstring>

namespace realism::hero {
constexpr float slow = 0.05f;
constexpr float playerRate = 1.f / slow;
constexpr float assisted = .2f;
constexpr float fineStep = 1.f / 3000.f;

// The Xbox 1.0.2.1 player natives take a local player index, not a Ped.
// The setter and getter access the same multiplier used by the ped clock.
inline float localRate() { return PLAYER::_0x3D2CC1941DB023F0(0); }
inline void localRate(float rate) { PLAYER::_0xB916583434FD0762(0, rate); }

struct Timing {
    const volatile float* script = nullptr;
    const volatile float* effective = nullptr;
    float* minimum = nullptr;

    // Check both timer loads, the script slot and the local multiplier
    // accessors before using the build-specific timer data. No code edits.
    static Timing locate(uintptr_t base) {
        if (!base) return {};
        __try {
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 64 || dos->e_lfanew > 4096) return {};
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
            if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != 1794606036 ||
                nt->OptionalHeader.SizeOfImage != 0x0B06D000) return {};
            const auto* bytes = reinterpret_cast<const unsigned char*>(base);
            if (memcmp(bytes + 0x222607D, "\xc5\xfa\x10\x0d\xdb\x15\x62\x04", 8) ||
                memcmp(bytes + 0x222609C, "\xc5\xfa\x10\x1d\xbc\x15\x62\x04", 8) ||
                memcmp(bytes + 0x3E957C2, "\xc5\xfa\x11\x05\x2a\x31\xf4\x02", 8) ||
                memcmp(bytes + 0x3E95835, "\xc5\xfa\x11\x05\x43\x03\xf6\x02", 8) ||
                memcmp(bytes + 0x450F8C1, "\x48\x8b\x80\xa8\x10\0\0\xc5\xfa\x11\xb0\xa4\x0c\0\0", 15) ||
                memcmp(bytes + 0x4515FB5, "\x48\x8b\x80\xa8\x10\0\0\xc5\xfa\x10\xb0\xa4\x0c\0\0", 15)) return {};
            return {reinterpret_cast<const float*>(base + 0x6DD88F4),
                    reinterpret_cast<const float*>(base + 0x6DF5B80),
                    reinterpret_cast<float*>(base + 0x6847660)};
        } __except(EXCEPTION_EXECUTE_HANDLER) { return {}; }
    }

    bool replaceStep(float expected, float desired) const {
        __try {
            return std::atomic_ref<float>(*minimum).compare_exchange_strong(expected, desired);
        } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
};

class Power {
    Timing clock{};
    Movement movement;
    float savedStep = 0.f, world = slow;
    bool active = false;
    bool ownsPlayer = false;
    bool ownsWorld = false;

    bool apply() {
        // Leave the game's time lock alone. Never accelerate the player
        // until the world really is running at the requested rate.
        if (*clock.script != 1.f && *clock.script != world) return false;
        if (*clock.script == 1.f) {
            MISC::SET_TIME_SCALE(world);
            ownsWorld = *clock.script == world;
        }
        if (!ownsWorld || *clock.effective != world) return false;
        const float rate = localRate();
        if (rate == 1.f) {
            localRate(1.f / world);
            ownsPlayer = localRate() == 1.f / world;
        } else if (rate != 1.f / world) return false;
        return ownsPlayer;
    }

public:
    void connect(Timing timing, PlayerMotion motion = {}) {
        stop();
        clock = timing;
        movement.motion = timing.minimum ? motion : PlayerMotion{};
    }
    bool enabled() const { return active; }
    void onFoot(Ped player, uint64_t sample) {
        if (!active || !ownsWorld || !ownsPlayer || *clock.effective != world) return;
        movement.update(player, sample, 1.f / world);
        if (world == slow && movement.needsSupport()) {
            // Release our two multipliers as a pair and verify the
            // replacement before allowing any assisted movement.
            if (*clock.script != slow || localRate() != playerRate) { stop(); return; }
            MISC::SET_TIME_SCALE(assisted);
            if (*clock.script != assisted) { stop(); return; }
            world = assisted;
            localRate(1.f / world);
            if (*clock.effective != world || localRate() != 1.f / world) {
                if (localRate() == playerRate) localRate(1.f);
                stop();
                showNotification("Superhero off. Player speed unavailable.");
                return;
            }
            showNotification("Superhero  /  Movement assist  /  20% world speed");
        }
    }

    void stop() {
        if (!active) return;
        active = false;
        movement.stop();
        if (ownsPlayer && localRate() == 1.f / world) localRate(1.f);
        if (ownsWorld && *clock.script == world) MISC::SET_TIME_SCALE(1.f);
        if (savedStep != 0.f) clock.replaceStep(fineStep, savedStep);
        savedStep = 0.f;
        world = slow;
        ownsWorld = ownsPlayer = false;
    }

    void toggle() {
        if (active) {
            stop();
            showNotification("Superhero off");
            return;
        }
        if (!clock.minimum) {
            showNotification("Superhero unavailable on this build");
            return;
        }
        const float step = std::atomic_ref<float>(*clock.minimum).load();
        if (*clock.script != 1.f || *clock.effective != 1.f || localRate() != 1.f ||
            !(step > 0.f && step <= 0.034f)) {
            showNotification("Superhero unavailable. Check Focus or other time effects.");
            return;
        }
        // A 1/30 s lower bound would consume the entire slow frame.
        // Leave smaller existing steps alone, and restore only our own change.
        if (step > fineStep) {
            if (!clock.replaceStep(step, fineStep)) {
                showNotification("Superhero unavailable. Timer changed.");
                return;
            }
            savedStep = step;
        }
        active = true;
        update();
        if (active) showNotification("Superhero on  /  5% world speed");
    }

    void update() {
        if (!active) return;
        const float step = std::atomic_ref<float>(*clock.minimum).load();
        if (!(step > 0.f && step <= fineStep) || !apply()) {
            stop();
            showNotification("Superhero off. Game timing changed.");
        }
    }
};
}
