#pragma once
#include "natives.h"
#include "rules.hpp"
#include "limbs.hpp"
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
    Time nextGasp = 0;
    uint64_t removed = 0;
    int postKnockoutHealth = 0;
    void release(Ped p) {
        if (!living(p)) return;
        if (blockedWeapons) PED::SET_PED_CONFIG_FLAG(p, 197, FALSE);
        if (slowed) {
            PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
            PED::_FAKE_SET_PED_LOCO_INJURED(p, FALSE, 0.f);
        }
        if (injury.wake || injury.bleedUntil || yielded) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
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

inline void wound(Ped player, Ped p, Actor& a, int hp, const Settings& s, Time now, Hash weapon) {
    alignas(16) uint64_t bone[2]{};
    if (!PED::GET_PED_LAST_DAMAGE_BONE(p, reinterpret_cast<Any>(bone))) return;
    const auto part = static_cast<Hash>(bone[0]);
    Hit hit = classify(part);
    if (hit == Hit::Other) return;
    const bool head = hit == Hit::Head;
    const bool down = hp <= 0 || ENTITY::IS_ENTITY_DEAD(p);
    const auto bit = limbMask(part);
    if (s.shotgun && bit && !(a.removed & bit) && weapon &&
        WEAPON::IS_WEAPON_SHOTGUN(weapon) && limbs::apply(p, player, bit)) {
        a.removed |= bit;
        if (down || !living(p)) return;
    }
    if (hit == Hit::Neck) {
        if (!s.neck || !weapon || a.injury.bleedUntil) return;
        if (down) {
            if (!nativeExists(0x74639FCA8E43717Cull)) return;
            PED::RESURRECT_PED(p);
            hp = std::max(1, a.health / 2);
            ENTITY::SET_ENTITY_HEALTH(p, hp, Ped{}, FALSE, FALSE);
            if (!living(p)) return;
        }
        a.injury.startBleeding(now, hp);
        a.yielded = false;
        unarm(p);
        if (PED::IS_PED_ON_FOOT(p)) TASK::TASK_COWER(p, 10000, player, 0);
        return;
    }
    if (a.injury.bleedUntil) return;
    if (head && roll() < s.fatality) {
        if (!down) ENTITY::SET_ENTITY_HEALTH(p, 0, Ped{}, FALSE, FALSE);
        return;
    }
    if (down) {
        if (!head || !nativeExists(0x74639FCA8E43717Cull)) return;
        PED::RESURRECT_PED(p);
        hp = std::max(1, a.health / 3);
        ENTITY::SET_ENTITY_HEALTH(p, hp, Ped{}, FALSE, FALSE);
        if (!living(p)) return;
    }
    // Critical limb hits are estimated from health loss. The yellow UI
    // indicator has no event in this SDK.
    const bool critical = hp <= 30 || a.health - hp >= 40 || PED::WAS_PED_KNOCKED_OUT(p);
    a.injury.mark(hit, critical, now, s.unconscious);
    if (s.pain && nativeExists(0xFC75A31343651E99ull)) AUDIO::PLAY_PAIN(p, 1, 1.f, FALSE, FALSE);
    if (a.injury.wake) {
        a.yielded = a.threatened = false;
        a.lastAim = a.nextSurrender = 0;
        a.postKnockoutHealth = hp;
        TASK::TASK_KNOCKED_OUT(p, 0, FALSE);
    } else {
        a.nextFlee = now;
    }
}

inline void updateInjury(Ped player, Ped p, Actor& a, Time now, const Settings& s, bool aimed) {
    auto& injury = a.injury;
    if (injury.bleedUntil) {
        const int current = ENTITY::GET_ENTITY_HEALTH(p);
        const int remaining = injury.remainingHealth(now, current);
        if (remaining < current) {
            ENTITY::SET_ENTITY_HEALTH(p, remaining, player, FALSE, FALSE);
            a.health = remaining;
        }
        if (remaining > 0 && now >= a.nextGasp) {
            if (s.pain && nativeExists(0xFC75A31343651E99ull)) AUDIO::PLAY_PAIN(p, 1, 1.f, FALSE, FALSE);
            if (PED::IS_PED_ON_FOOT(p)) TASK::TASK_DUCK(p, 750);
            a.nextGasp = now + (injury.bleedUntil - now > 4000 ? 1250 : 2100);
        }
        return;
    }
    if (a.postKnockoutHealth) {
        // The knockout task sets health to 10 on this build.
        if (ENTITY::GET_ENTITY_HEALTH(p) == 10 && a.postKnockoutHealth > 10)
            ENTITY::SET_ENTITY_HEALTH(p, a.postKnockoutHealth, Ped{}, FALSE, FALSE);
        a.postKnockoutHealth = 0;
    }
    if (injury.awaken(now)) {
        TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        if (s.pain && nativeExists(0xFC75A31343651E99ull)) AUDIO::PLAY_PAIN(p, 1, 1.f, FALSE, FALSE);
        a.recovered = true;
        a.yielded = a.threatened = false;
        a.lastAim = a.nextSurrender = 0;
        a.nextFlee = now;
    }
    if (injury.wake) return;
    if (injury.arm && s.arms) {
        unarm(p);
        if (!PED::GET_PED_CONFIG_FLAG(p, 197)) {
            PED::SET_PED_CONFIG_FLAG(p, 197, TRUE);
            a.blockedWeapons = true;
        }
    }
    if (s.movement && injury.legs() && PED::IS_PED_ON_FOOT(p)) {
        PED::_FAKE_SET_PED_LOCO_INJURED(p, TRUE, injury.legs() == 2 ? 1.f : 0.6f);
        PED::SET_PED_MOVE_RATE_OVERRIDE(p, injury.legs() == 2 ? 0.18f : 0.55f);
        a.slowed = true;
    }
    // Let an aimed weapon interrupt flight after a knockout. A renewed
    // threat never rerolls the ordinary group's resistance chance.
    if (a.recovered && s.intimidation && aimed && PED::IS_PED_ON_FOOT(p)) {
        if (!a.threatened || now >= a.nextSurrender) {
            if (!a.threatened && PED::IS_PED_FLEEING(p)) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
            unarm(p);
            if (injury.arm || injury.legs() == 2) TASK::TASK_COWER(p, 1500, player, 0);
            else TASK::TASK_HANDS_UP(p, 1500, player, -1, 0);
            a.nextSurrender = now + 1100;
        }
        a.yielded = a.threatened = true;
        return;
    }
    if (a.threatened) {
        a.threatened = a.yielded = false;
        a.nextFlee = now;
        a.nextSurrender = 0;
    }
    if (now >= a.nextFlee && !a.yielded && (injury.legs() || injury.arm || a.recovered)) {
        if (!PED::IS_PED_FLEEING(p) && PED::IS_PED_ON_FOOT(p))
            TASK::TASK_FLEE_PED(p, player, 0, 0);
        a.nextFlee = now + 4500;
    }
}

inline void confront(Ped player, Ped p, Actor& a, const Actors& actors,
                     Time sample, Time now, const Settings& s) {
    if (a.recovered || a.injury.wake || a.injury.bleedUntil || !PED::IS_PED_ON_FOOT(p)) return;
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
        TASK::TASK_HANDS_UP(p, 3000, player, -1, 0);
        a.nextSurrender = now + 2300;
    }
}
}
