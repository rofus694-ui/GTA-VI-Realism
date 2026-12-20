#pragma once
#include "natives.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace realism::hero {
// Ground speed in metres per wall-clock second. Corrections are bounded by
// the inverse world speed. Never build up extra speed against an obstacle.
struct Pace {
    float rate = 1.f;
    float speed = 0.f;
    Vector3 origin{};
    uint64_t since = 0;

    bool observe(Vector3 position, uint64_t time, float normal, float maxRate) {
        if (!since || time - since > 350) {
            rate = 1.f;
            origin = position;
            since = time;
            return false;
        }
        const auto ms = time - since;
        if (ms < 90) return false;
        const float dx = position.x - origin.x, dy = position.y - origin.y;
        speed = std::sqrt(dx*dx + dy*dy) * 1000.f / static_cast<float>(ms);
        origin = position;
        since = time;
        if (!std::isfinite(speed) || speed < .015f || speed > 1.65f * normal) rate = 1.f;
        else if (speed < normal * .87f || speed > normal * 1.13f)
            rate = std::clamp(rate * std::clamp(normal / speed, .5f, 3.f), 1.f, maxRate);
        return true;
    }
};

// Xbox Series 1.0.2.1. The local player clock and the locomotion override
// are separate. Verify both movement natives, including their component
// lookup and field offsets. Only touch the active player's movement rate.
struct MoveSlot {
    float rate;
    unsigned char enabled;
};
static_assert(offsetof(MoveSlot, enabled) == 4);

struct PlayerMotion {
    uintptr_t image = 0;
    static PlayerMotion locate(uintptr_t base) {
        if (!base) return {};
        __try {
            const auto* code = reinterpret_cast<const unsigned char*>(base);
            if (memcmp(code + 0x526E340, "\x56\x48\x83\xec\x20\xe8\x86\x8f\x1c\xfb\x48\x85", 12) ||
                memcmp(code + 0x4B0330, "\x84\xc9\x75\x08\x48\x8b\x05\xfd\x6a\x6a\x0a\xc3", 12) ||
                memcmp(code + 0x4D9F7C0, "\x89\xc8\x25\x00\x00\x3e\x00\x3d\x00\x00\x06\x00\x75\x3a", 14) ||
                memcmp(code + 0x4BE35F1, "\x8b\x89\x9c\0\0\0\xe8\xc4\xc1\x1b\0", 11) ||
                memcmp(code + 0x4BE3609, "\xc6\x80\x20\x1d\0\0\x01\xc5\xca\xc2\xc9\x01\xc5\xf0\x55\xc0"
                                         "\xc5\xfa\x11\x80\x1c\x1d\0\0", 24) ||
                memcmp(code + 0x4BEE4A9, "\x8b\x89\x9c\0\0\0\xe8\x0c\x13\x1b\0\x48\x85\xc0\x74\x07"
                                         "\xc6\x80\x20\x1d\0\0\0", 23)) return {};
            return {base};
        } __except(EXCEPTION_EXECUTE_HANDLER) { return {}; }
    }

    MoveSlot* resolve(Ped p) const {
        if (!image || !p.valid()) return nullptr;
        alignas(16) Ped ref = p;
        const auto entity = reinterpret_cast<uintptr_t (*)(const Ped*)>(image + 0x526E340)(&ref);
        if (!entity || entity != *reinterpret_cast<const uintptr_t*>(image + 0xAB56E38)) return nullptr;
        const auto id = *reinterpret_cast<const uint32_t*>(entity + 0x9c);
        if ((id & 0x3e0000) != 0x60000) return nullptr;
        const auto component = reinterpret_cast<uintptr_t (*)(uint32_t)>(image + 0x4D9F7C0)(id);
        return component ? reinterpret_cast<MoveSlot*>(component + 0x1d1c) : nullptr;
    }
};

template<class Lookup>
class MovementControl {
    Ped owner{};
    float applied = 1.f;
    Pace pace;
    bool reported = false;

    bool change(Ped p, float next) {
        __try {
            auto* slot = motion.resolve(p);
            if (!slot) return false;
            if (owner == p && slot->enabled == 1 && slot->rate == applied) {
                if (next == 1.f) {
                    PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
                    PED::_0xA61F8F084BE6748A(p);
                    owner = {};
                    applied = 1.f;
                    return true;
                }
            } else {
                if (slot->enabled || next == 1.f) return false;
                // The native caps input at 1.15. First confirm ownership
                // with an in-range value on the expected component.
                constexpr float marker = 1.015625f;
                PED::SET_PED_MOVE_RATE_OVERRIDE(p, marker);
                if (slot->enabled != 1 || slot->rate != marker) {
                    PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
                    PED::_0xA61F8F084BE6748A(p);
                    return false;
                }
            }
            slot->rate = next;
            owner = p;
            applied = next;
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

public:
    Lookup motion{};
    void release() {
        if (owner.valid()) change(owner, 1.f);
        owner = {};
        applied = 1.f;
        pace = {};
    }
    void stop() { release(); reported = false; }

    void update(Ped p, uint64_t sample, float maxRate) {
        if (!motion.image) return;
        if (owner.valid() && p != owner) release();
        if (!PED::IS_PED_ON_FOOT(p)) { release(); return; }
        const float normal = TASK::IS_PED_SPRINTING(p) ? 7.f : TASK::IS_PED_RUNNING(p) ? 4.5f :
                             TASK::IS_PED_WALKING(p) ? 1.6f : 0.f;
        if (!normal || PED::IS_PED_RAGDOLL(p) || ENTITY::IS_ENTITY_IN_AIR(p) ||
            PED::IS_PED_JUMPING(p) || PED::IS_PED_FALLING(p) || PED::IS_PED_CLIMBING(p) ||
            PED::IS_PED_VAULTING(p) || PED::IS_PED_SWIMMING(p) || TASK::IS_PED_GETTING_UP(p)) {
            release();
            return;
        }
        const bool measured = pace.observe(ENTITY::GET_ENTITY_COORDS(p, FALSE), sample, normal, maxRate);
        const float previous = applied;
        if (pace.rate > 1.f || owner.valid()) {
            if (!change(p, pace.rate)) {
                if (!reported) logLine("GTA VI Realism: player movement override unavailable or already in use.");
                reported = true;
                release();
                return;
            }
        }
        if (!reported && measured && (previous == maxRate || (previous > 1.f && pace.rate == previous))) {
            char line[160]{};
            std::snprintf(line, sizeof line, "GTA VI Realism: Superhero on foot %.2f m/s, target %.2f, movement rate %.2f.",
                          pace.speed, normal, previous);
            logLine(line);
            reported = true;
        }
    }
};
using Movement = MovementControl<PlayerMotion>;
}
