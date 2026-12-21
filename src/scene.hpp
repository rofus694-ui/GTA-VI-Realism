#pragma once
#include "natives.h"
#include "rules.hpp"
#include "limbs.hpp"
#include "breath.hpp"
#include <random>
#include <map>

namespace realism {
constexpr Hash unarmed = 0x5595784F;
inline std::mt19937& randomEngine() {
    static std::mt19937 engine(static_cast<unsigned>(GetTickCount64()));
    return engine;
}
inline int roll() { return std::uniform_int_distribution<int>(0, 99)(randomEngine()); }

inline bool exists(Ped p) { return p.valid() && ENTITY::DOES_ENTITY_EXIST(p); }
inline bool living(Ped p) { return exists(p) && !ENTITY::IS_ENTITY_DEAD(p); }
inline bool protagonist(Ped p) {
    auto record = PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(p);
    if (!record.valid()) return false;
    auto id = PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(record);
    return id == 0x072B3FF4 || id == 0xD058819F;
}
inline bool npc(Ped p) {
    return exists(p) && ENTITY::IS_ENTITY_A_PED(p) && !PED::IS_PED_A_PLAYER(p) &&
           PED::IS_PED_HUMAN(p) && !protagonist(p);
}
inline uint64_t modelOf(Entity e) {
    return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e);
}
inline bool officer(Ped p) {
    static constexpr uint64_t models[]{
#include "officers.inc"
    };
    const auto model = modelOf(p);
    return std::find(std::begin(models), std::end(models), model) != std::end(models);
}
inline float distance2(Vector3 a, Vector3 b) {
    float x = a.x-b.x, y = a.y-b.y, z = a.z-b.z;
    return x*x + y*y + z*z;
}
inline Vector3 pos(Entity p) { return ENTITY::GET_ENTITY_COORDS(p, FALSE); }
inline bool sees(Ped p, Ped target, float d2) {
    return d2 < 85.f * 85.f && (d2 < 4.f || PED::IS_PED_FACING_PED(p, target, 115.f)) &&
           ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(p, target, FALSE, FALSE);
}
inline Ped targetPed() {
    alignas(16) Entity target{};
    const int player = PLAYER::GET_PLAYER_INDEX();
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(player, reinterpret_cast<Any>(&target)) &&
        !PLAYER::GET_PLAYER_TARGET_ENTITY(player, reinterpret_cast<Any>(&target))) return {};
    return npc(target) ? target : Entity{};
}

// The script VM returns a managed snapshot, with 16-byte references at +0x28.
// As in Simple Menu, copy it before the next native call.
inline size_t nearby(Ped player, std::array<Ped,512>& out) {
    alignas(16) uintptr_t data[8]{};
    PED::GET_PED_NEARBY_PEDS(player, reinterpret_cast<Any>(data), -1);
    if (!data[0]) return 0;
    __try {
        const auto count = *reinterpret_cast<const uint64_t*>(data[0] + 0x10);
        if (count > out.size()) return 0;
        std::memcpy(out.data(), reinterpret_cast<const void*>(data[0] + 0x28), count * sizeof(Ped));
        return count;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

struct ByHandle {
    bool operator()(const Entity& a, const Entity& b) const {
        return a.a < b.a || (a.a == b.a && a.b < b.b);
    }
};
enum class Reaction { None, Backward, NeckStanding, NeckDown };
struct Motion {
    Reaction kind = Reaction::None;
    unsigned choice = 0;
    Hash dict = 0, clip = 0;
    Time check = 0, retry = 0, started = 0;
    bool confirmed = false, waiting = false, reported = false;
    void stop(Ped p) {
        if (dict && nativeExists(0x2BF15FF56800C95Eull))
            TASK::STOP_ANIM_TASK(p, static_cast<int>(dict), static_cast<int>(clip), .15f);
        *this = {};
    }
};

struct Actor {
    bool police = false;
    int health = 0;
    Injury injury;
    Time lastSeen = 0, lastInjuryCheck = 0, lastAim = 0, nextSurrender = 0, nextFlee = 0, nextHealthCheck = 0;
    bool yielded = false, blockedWeapons = false, slowed = false;
    Time isolatedUntil = 0, nextPhoneCheck = 0, defenseUntil = 0, nextCombat = 0, nextBurst = 0;
    bool disarmed = false, standingFallback = false;
    Motion motion;
    bool neckLow = false, ownsEventBlock = false;
    Time nextFall = 0, sampledFire = 0, nextHold = 0;
    Hash lastBone = 0;
    int headIndex = -2, footIndex = -2;
    void finishHoldUp(Ped p) {
        if (disarmed && !blockedWeapons && living(p)) PED::SET_PED_CONFIG_FLAG(p, 197, FALSE);
        disarmed = false;
        if (!threatened) { lastAim = 0; yielded = false; }
    }
    bool recovered = false, threatened = false;
    Time heardBurst = 0;
    bool reportsSound = false;
    Time nextGasp = 0, nextFloor = 0, priorityUntil = 0;
    uint64_t removed = 0;
    bool sleeping = false, sleepPhysics = false;
    bool floor = false, knocked = false, closePose = false;
    bool subtitle = false;
    bool corpse = false, limited = false, poseVerified = false;
    int neckIndex = -2, chestIndex = -2, leftIndex = -2, rightIndex = -2;
    int wrist[2]{-2, -2};
    Time poseStart = 0, poseProbe = 0, lastWound = 0, deathTime = 0, nextWakeCheck = 0;
    unsigned poseVariant = 0;
    // Only undo event blocking we enabled. Avoid competing with the
    // ambient threat/surrender task for control of both arms.
    void protectReaction(Ped p) {
        if (!ownsEventBlock && nativeExists(0x0FCD5772D974C514ull) &&
            nativeExists(0x9268240B607556B2ull) && !PED::_GET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p)) {
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
            ownsEventBlock = true;
        }
    }
    void endReaction(Ped p) {
        motion.stop(p);
        if (ownsEventBlock) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
        ownsEventBlock = false;
        nextHold = 0;
    }
    void limit(Ped p, float rate) {
        PED::SET_PED_MAX_MOVE_BLEND_RATIO(p, rate);
        limited = true;
    }
    void unlimit(Ped p) {
        if (limited) PED::SET_PED_MAX_MOVE_BLEND_RATIO(p, 3.f);
        limited = false;
    }
    void leaveFloor(Ped p) {
        if (!floor) return;
        if (limited) unlimit(p);
        if (nativeExists(0xA61F8F084BE6748Aull)) PED::_0xA61F8F084BE6748A(p);
        else PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
        floor = false;
        nextFloor = 0;
    }
    void endSleep(Ped p) {
        if (!sleeping) return;
        // A physics timer runs in world time. In slow motion it can
        // still be active long after the real-time deadline.
        TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
        if (sleepPhysics && PED::IS_PED_RAGDOLL(p) && nativeExists(0xA95AB1D54ED7C88Full)) {
            PED::SET_PED_CAN_RAGDOLL(p, FALSE);
            PED::SET_PED_CAN_RAGDOLL(p, TRUE);
        }
        sleeping = sleepPhysics = false;
    }
    void release(Ped p) {
        if (!exists(p)) return;
        endReaction(p);
        if (ENTITY::IS_ENTITY_DEAD(p)) return;
        endSleep(p);
        unlimit(p);
        leaveFloor(p);
        if (blockedWeapons || disarmed) PED::SET_PED_CONFIG_FLAG(p, 197, FALSE);
        if (slowed) {
            PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
            PED::_FAKE_SET_PED_LOCO_INJURED(p, FALSE, 0.f);
        }
        if (injury.occupied() || threatened) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    }
};
using Actors = std::map<Ped,Actor,ByHandle>;

inline void unarm(Ped p) {
    if (WEAPON::IS_PED_ARMED(p, 7))
        WEAPON::SET_CURRENT_PED_WEAPON(p, unarmed, TRUE, 0, FALSE, FALSE, 0);
}

// Check holsters once on confrontation, including NPCs who haven't drawn yet.
inline bool carryingGun(Ped p) {
    if (WEAPON::IS_PED_ARMED(p, 6)) return true;
    const int inventory = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(p);
    if (!inventory || inventory == -1) return false;
    for (int point = 0; point <= 17; ++point) {
        alignas(16) uint32_t guid[4]{}, item[32]{};
        if (!vh::invoke<BOOL>(0xA71ADD9A96D61DDEull, p, guid, point, FALSE) ||
            !vh::invoke<BOOL>(0x3B546F7668FF1710ull, inventory, guid, item, FALSE)) continue;
        if (!item[4] || !WEAPON::IS_WEAPON_VALID(item[4])) continue;
        const auto group = WEAPON::GET_WEAPONTYPE_GROUP(item[4]);
        if (group && group != tag("group_unarmed") && group != tag("group_melee") &&
            group != tag("group_thrown") && group != tag("group_petrolcan")) return true;
    }
    return false;
}

inline Hash equippedWeapon(Ped p) {
    alignas(16) uint64_t result[2]{};
    WEAPON::GET_CURRENT_PED_WEAPON(p, reinterpret_cast<Any>(result), 0, FALSE);
    return static_cast<Hash>(result[0]);
}

#include "ground.inc"
#include "gestures.inc"
#include "reactions.inc"
#include "impacts.inc"

// A scripted hands-up or flee task replaces the game's cash handover.
// Only affect the decision to draw. The robbery script owns the interaction.
inline void confront(Ped, Ped p, Actor& a, const Actors& actors,
                     Time sample, const Settings& s, int (*draw)() = roll) {
    if (a.police || a.recovered || a.injury.occupied() || a.injury.grounded(s) ||
        !PED::IS_PED_ON_FOOT(p)) return;
    if (!a.lastAim || sample - a.lastAim > 3500) {
        const bool armed = carryingGun(p);
        int members = 1;
        if (armed) {
            const Entity group = PED::GET_PED_GROUP_INDEX(p);
            if (group.valid()) {
                for (const auto& [other, state] : actors) {
                    if (other != p && sample - state.lastSeen < 500 && living(other) &&
                        PED::IS_PED_GROUP_MEMBER(other, group, FALSE) && ++members >= 4) break;
                }
            }
        }
        a.yielded = armed && !resists(s, a.injury.canCall(s), members, draw());
    }
    a.lastAim = sample;
    if (a.yielded && !a.disarmed && !a.blockedWeapons) {
        unarm(p);
        if (!PED::GET_PED_CONFIG_FLAG(p, 197)) {
            PED::SET_PED_CONFIG_FLAG(p, 197, TRUE);
            a.disarmed = true;
        }
    }
}
}
