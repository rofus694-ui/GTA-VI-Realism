#pragma once
#include "natives.h"
#include "rules.hpp"
#include "limbs.hpp"
#include "breath.hpp"
#include <random>
#include <map>

namespace realism {
constexpr Hash unarmed = 0x5595784F;
inline int roll() {
    static std::mt19937 engine(static_cast<unsigned>(GetTickCount64()));
    return std::uniform_int_distribution<int>(0, 99)(engine);
}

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
    return npc(target) && living(target) ? target : Entity{};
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
struct Actor {
    bool police = false;
    int health = 0;
    Injury injury;
    Time lastSeen = 0, lastAim = 0, nextSurrender = 0, nextFlee = 0, nextHealthCheck = 0;
    bool yielded = false, blockedWeapons = false, slowed = false;
    bool isolated = false;
    bool recovered = false, threatened = false;
    Time heardBurst = 0;
    bool reportsSound = false;
    Time nextGasp = 0, nextFloor = 0, priorityUntil = 0;
    uint64_t removed = 0;
    int postKnockoutHealth = 0;
    bool floor = false, guarded = false, knocked = false, closePose = false;
    bool subtitle = false;
    int neckIndex = -2, chestIndex = -2, leftIndex = -2, rightIndex = -2;
    void unguard(Ped p) {
        if (guarded) ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, TRUE);
        guarded = false;
    }
    void leaveFloor(Ped p) {
        if (!floor) return;
        vh::invoke<void>(0xD4284D0DB6C62766ull, p, 0);
        if (nativeExists(0x3AF3ADE13DC2D490ull)) vh::invoke<void>(0x3AF3ADE13DC2D490ull, p, TRUE);
        floor = false;
        nextFloor = 0;
    }
    void release(Ped p) {
        if (!exists(p)) return;
        unguard(p);
        if (ENTITY::IS_ENTITY_DEAD(p)) return;
        leaveFloor(p);
        if (blockedWeapons) PED::SET_PED_CONFIG_FLAG(p, 197, FALSE);
        if (slowed) {
            PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
            PED::_FAKE_SET_PED_LOCO_INJURED(p, FALSE, 0.f);
        }
        if (injury.occupied() || yielded) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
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

#include "reactions.inc"

inline void confront(Ped player, Ped p, Actor& a, const Actors& actors,
                     Time sample, Time now, const Settings& s) {
    if (a.recovered || a.injury.occupied() || (s.movement && a.injury.legs() == 2) || !PED::IS_PED_ON_FOOT(p)) return;
    if (!a.lastAim || sample - a.lastAim > 3500) {
        int members = 1;
        const Entity group = PED::GET_PED_GROUP_INDEX(p);
        if (group.valid()) {
            for (const auto& [other, state] : actors) {
                if (other != p && sample - state.lastSeen < 500 && living(other) &&
                    PED::IS_PED_GROUP_MEMBER(other, group, FALSE) && ++members >= 4) break;
            }
        }
        // A resistance roll leaves the choice of drawing to the original AI.
        const bool armed = carryingGun(p);
        a.yielded = !resists(s, armed && a.injury.canCall(s), members, roll());
        a.nextSurrender = 0;
    }
    a.lastAim = sample;
    if (a.yielded && now >= a.nextSurrender) {
        unarm(p);
        if (a.injury.arms() && s.arms) TASK::TASK_COWER(p, 3000, player, 0);
        else TASK::TASK_HANDS_UP(p, 3000, player, -1, 0);
        a.nextSurrender = now + 2300;
    }
}
}
