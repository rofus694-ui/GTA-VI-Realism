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
            if (memcmp(code + 0x4B0330, "\x84\xc9\x75\x08\x48\x8b\x05\xfd\x6a\x6a\x0a\xc3", 12) ||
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
        // Use the very same local-player lookup as the clock setter.
        // Confirm both the current script handle and the native's write
        // before touching the movement component.
        if (p != PLAYER::PLAYER_PED_ID()) return nullptr;
        const auto entity = *reinterpret_cast<const uintptr_t*>(image + 0xAB56E38);
        if (!entity) return nullptr;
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
    bool reported = false, restoreNeutral = false;
    bool limited = false;
    unsigned slowSamples = 0;
    float assist = 0.f;
    uint64_t lastPush = 0;

    bool change(Ped p, float next) {
        __try {
            auto* slot = motion.resolve(p);
            if (!slot) return false;
            if (owner == p && slot->enabled == 1 && slot->rate == applied) {
                if (next == 1.f) {
                    PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
                    if (!restoreNeutral) PED::_0xA61F8F084BE6748A(p);
                    owner = {};
                    applied = 1.f;
                    return true;
                }
            } else {
                if (next == 1.f || slot->enabled > 1 || (slot->enabled && slot->rate != 1.f)) return false;
                restoreNeutral = slot->enabled == 1;
                // The native caps input at 1.15. First confirm ownership
                // with an in-range value on the expected component.
                constexpr float marker = 1.015625f;
                PED::SET_PED_MOVE_RATE_OVERRIDE(p, marker);
                if (slot->enabled != 1 || slot->rate != marker) {
                    PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
                    if (!restoreNeutral) PED::_0xA61F8F084BE6748A(p);
                    return false;
                }
            }
            slot->rate = next;
            owner = p;
            applied = next;
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

    // When the normal movement override isn't available, compensate
    // using bounded horizontal impulses at 1/5 time. Follow the actual
    // direction of motion (including strafing) and never push from rest.
    void support(Ped p, uint64_t sample, float normal, bool measured) {
        const auto v = vh::invoke<Vector3>(0x95BE623A0D24F67Eull, p, FALSE);
        const float h = std::sqrt(v.x*v.x + v.y*v.y);
        if (!(h >= normal * .45f && h <= normal * 5.5f) ||
            !(std::abs(v.z) < 1.5f) || !(pace.speed >= normal * .06f && pace.speed < normal * 1.2f)) {
            assist = 0.f;
            return;
        }
        if (measured) {
            const float error = normal - pace.speed;
            const float delta = std::clamp(error * 4.f, -5.f, 5.f);
            assist = std::clamp(assist + delta, 0.f, 5.f * normal);
        }
        if (assist <= .01f || lastPush == sample) return;
        const auto k = assist / h;
        ENTITY::APPLY_FORCE_TO_ENTITY(p, 1, {v.x*k, v.y*k, 0.f}, {}, 0, FALSE, TRUE, TRUE, FALSE, TRUE);
        lastPush = sample;
    }

public:
    Lookup motion{};
    bool needsSupport() const { return limited; }
    void release() {
        if (owner.valid()) change(owner, 1.f);
        owner = {};
        applied = 1.f;
        pace = {};
        assist = 0.f;
        slowSamples = 0;
    }
    void stop() { release(); reported = limited = false; lastPush = 0; }

    void update(Ped p, uint64_t sample, float maxRate) {

        if (owner.valid() && p != owner) release();
        if (!PED::IS_PED_ON_FOOT(p)) { release(); return; }
        const float normal = TASK::IS_PED_SPRINTING(p) ? 7.f : TASK::IS_PED_RUNNING(p) ? 4.5f :
                             TASK::IS_PED_WALKING(p) ? 1.6f : 0.f;
        if (!normal || PED::IS_PED_RAGDOLL(p) || ENTITY::IS_ENTITY_IN_AIR(p) ||
            PED::IS_PED_JUMPING(p) || PED::IS_PED_FALLING(p) || PED::IS_PED_CLIMBING(p) ||
            PED::IS_PED_VAULTING(p) || PED::IS_PED_SWIMMING(p) || TASK::IS_PED_GETTING_UP(p)) {
            if (limited && lastPush && sample - lastPush < 500 && ENTITY::IS_ENTITY_IN_AIR(p)) {
                const auto v = vh::invoke<Vector3>(0x95BE623A0D24F67Eull, p, FALSE);
                const float h = std::sqrt(v.x*v.x + v.y*v.y);
                if (h > 7.f && h < 45.f) ENTITY::SET_ENTITY_VELOCITY(p, {v.x*7.f/h, v.y*7.f/h, v.z});
                lastPush = 0;
            }
            release();
            return;
        }
        const bool measured = pace.observe(ENTITY::GET_ENTITY_COORDS(p, FALSE), sample, normal, maxRate);
        if (limited) {
            support(p, sample, normal, measured);
            return;
        }
        const float previous = applied;
        if (measured) {
            if (pace.speed > normal * .02f && pace.speed < normal * .55f && previous >= maxRate)
                ++slowSamples;
            else slowSamples = 0;
        }
        if (pace.rate > 1.f || owner.valid()) {
            if (slowSamples >= 4 || !motion.image || !change(p, pace.rate)) {
                logLine("GTA VI Realism: switching to grounded movement assistance at 20% world speed.");
                limited = true;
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
