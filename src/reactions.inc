// Included by scene.hpp inside namespace realism.
inline void pain(Ped p, const Settings& s) {
    if (s.pain && nativeExists(0xFC75A31343651E99ull)) AUDIO::PLAY_PAIN(p, 1, 1.f, FALSE, FALSE);
}

inline void knockedOut(Ped p, Actor& a) {
    a.leaveFloor(p);
    a.postKnockoutHealth = ENTITY::GET_ENTITY_HEALTH(p);
    TASK::TASK_KNOCKED_OUT(p, 0, FALSE);
    a.knocked = true;
}

inline void clearCollapse(Ped p, int hp) {
    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
    if (nativeExists(0x773266317275327Cull)) PED::REVIVE_INJURED_PED(p);
    if (ENTITY::GET_ENTITY_HEALTH(p) != hp) ENTITY::SET_ENTITY_HEALTH(p, hp, Ped{}, FALSE, FALSE);
}

inline Hash damageBone(Ped p) {
    alignas(16) uint64_t bone[2]{};
    return PED::GET_PED_LAST_DAMAGE_BONE(p, reinterpret_cast<Any>(bone)) ? static_cast<Hash>(bone[0]) : 0;
}

// A hit can land on an ankle or a smaller foot bone. Verify its position
// against the leg skeleton, with a distance bound to reject unrelated hits.
inline Hit resolveHit(Ped p, Hash part) {
    const auto hit = classify(part);
    if (hit != Hit::Other || !part || part == tag("skel_root") ||
        part == tag("skel_pelvis") || part == tag("skel_spine3")) return hit;
    const auto index = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(part));
    if (index <= 0) return hit;
    const auto point = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, index);
    if (point.x == 0.f && point.y == 0.f && point.z == 0.f) return hit;
    constexpr Hash parts[]{tag("skel_l_foot"), tag("skel_r_foot"),
                           tag("skel_l_calf"), tag("skel_r_calf"),
                           tag("skel_l_toe0"), tag("skel_r_toe0")};
    Hit result = hit;
    float nearest = .17f * .17f;
    for (size_t j = 0; j < std::size(parts); ++j) {
        const int ref = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(parts[j]));
        if (ref <= 0) continue;
        const float gap = distance2(point, ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, ref));
        if (gap < nearest) {
            nearest = gap;
            result = j % 2 ? Hit::RightLeg : Hit::LeftLeg;
        }
    }
    return result;
}

inline void wound(Ped player, Ped p, Actor& a, int hp, const Settings& s, Time now, Hash weapon,
                  Hash part = 0, int (*draw)() = roll) {
    auto& injury = a.injury;
    if (injury.neck) return;
    if (!part) part = damageBone(p);
    if (!part) return;
    a.lastBone = part;
    const Hit hit = resolveHit(p, part);
    if (hit == Hit::Other && !weapon) return;
    const bool head = hit == Hit::Head;
    const bool down = hp <= 0 || ENTITY::IS_ENTITY_DEAD(p);
    const auto bit = limbMask(part);
    if (s.shotgun && bit && !(a.removed & bit) && weapon &&
        WEAPON::IS_WEAPON_SHOTGUN(weapon) && limbs::apply(p, player, bit)) {
        a.removed |= bit;
        if (down || !living(p)) return;
    }
    const bool neck = hit == Hit::Neck;
    if (neck && (!s.neck || !weapon)) return;
    if (head && draw() < s.fatality) {
        if (!down) ENTITY::SET_ENTITY_HEALTH(p, 0, Ped{}, FALSE, FALSE);
        return;
    }
    if (down) {
        if ((!head && !neck) || !nativeExists(0x74639FCA8E43717Cull)) return;
        PED::RESURRECT_PED(p);
        hp = std::max(1, a.health / 2);
        ENTITY::SET_ENTITY_HEALTH(p, hp, Ped{}, FALSE, FALSE);
        if (!living(p)) return;
    }
    if (a.disarmed) a.finishHoldUp(p);
    a.yielded = a.threatened = false;
    a.lastAim = a.nextSurrender = 0;
    a.nextFlee = now;
    if (neck) {
        a.leaveFloor(p);
        injury.startNeck(now);
        a.postKnockoutHealth = 0;
        a.nextGasp = 0;
        clearCollapse(p, std::max(hp, a.health));
        if (nativeExists(0x0D0FFA028A20618Cull) && nativeExists(0x46F179E0F2F92ADDull) &&
            ENTITY::GET_ENTITY_CAN_BE_DAMAGED(p)) {
            ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, FALSE);
            a.guarded = true;
        }
        unarm(p);
        if (PED::IS_PED_ON_FOOT(p)) TASK::TASK_COWER(p, 5000, player, 0);
        return;
    }

    // Marker colors aren't exposed. Ignore a stale knockout flag after waking.
    const bool ko = PED::WAS_PED_KNOCKED_OUT(p) != FALSE;
    const bool critical = hp <= 30 || a.health - hp >= 40 || (ko && !a.knocked);
    a.knocked = ko;
    const bool reacting = injury.panicUntil || injury.wake;
    const bool bothBefore = injury.grounded(s);
    const int chance = critical && !reacting && !injury.firstCriticalSeen && !head ? draw() : 99;
    injury.mark(hit, critical, now, s.unconscious, hp, injury.hits >= 3 ? draw() : 99, chance, s.blackout);
    const bool both = injury.grounded(s);
    if (both && !bothBefore) {
        a.nextFloor = a.nextFall = 0;
        logLine("GTA VI Realism: both leg sides recorded. Blocking standing recovery.");
    }
    if (reacting) return;
    if (injury.wake) {
        pain(p, s);
        if (!both) knockedOut(p, a);
    } else if (injury.panicUntil) {
        unarm(p);
        // Keep an existing hit reaction. Standing cower and revive tasks
        // were snapping downed actors upright in the middle of a fall.
        if (!both && !a.floor && !PED::IS_PED_RAGDOLL(p) && PED::IS_PED_ON_FOOT(p)) {
            if (ko) clearCollapse(p, hp);
            TASK::TASK_COWER(p, 5000, player, 0);
        }
        a.nextGasp = 0;
    } else {
        pain(p, s);
        a.nextFloor = 0;
    }
}

inline void restrictArms(Ped player, Ped p, Actor& a, Time now) {
    unarm(p);
    if (!PED::GET_PED_CONFIG_FLAG(p, 197)) {
        PED::SET_PED_CONFIG_FLAG(p, 197, TRUE);
        a.blockedWeapons = true;
    }
    if (PED::IS_PED_CLIMBING(p) || PED::IS_PED_VAULTING(p) ||
        (nativeExists(0x4972AD4AA69BCBDBull) && PED::_IS_PED_CLIMBING_LADDER(p))) {
        TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
        if (!a.floor && !a.injury.downUntil && a.injury.legs() < 2)
            TASK::TASK_COWER(p, 1700, player, 0);
        a.nextFloor = 0;
        a.nextFlee = now + 2000;
    }
}

// IK targets last one frame. Resolve bone indices once per tracked actor.
// The injured hand rests near the chest, the other supports the upper arm.
inline void pose(Ped p, Actor& a) {
    if (!a.closePose || !exists(p)) return;
    static const bool supported = nativeExists(0x903113263CD8863Eull) && nativeExists(0x41A551CEC0BD72F7ull);
    if (!supported) return;
    const auto& i = a.injury;
    auto resolve = [&](int& index, Hash part) {
        if (index == -2) index = PED::GET_PED_BONE_INDEX(p, static_cast<int>(part));
        return index;
    };
    if (i.neck && a.neckIndex == -2) {
        for (auto part : {tag("skel_neck_1"), tag("skel_neck0"), tag("skel_neck1"), tag("skel_neck")}) {
            a.neckIndex = PED::GET_PED_BONE_INDEX(p, static_cast<int>(part));
            if (a.neckIndex >= 0) break;
        }
    }
    for (int hand : {3, 4}) {
        const bool left = hand == 3;
        if (a.removed & (left ? 0x38ull : 0x1C0ull)) continue;
        int target = -1;
        if (i.neck) target = a.neckIndex;
        else if (left && !i.leftArm && !(a.removed & 0x100ull))
            target = resolve(a.rightIndex, tag("skel_r_upperarm"));
        else if (!left && !i.rightArm && !(a.removed & 0x20ull))
            target = resolve(a.leftIndex, tag("skel_l_upperarm"));
        if (target < 0) target = resolve(a.chestIndex, tag("skel_spine3"));
        if (target < 0) continue;
        Vector3 offset{};
        offset.x = left ? -.055f : .055f;
        offset.y = i.neck ? .07f : .1f;
        PED::SET_IK_TARGET(p, hand, p, target, offset, 1, 160, 200);
    }
}

inline void updateInjury(Ped player, Ped p, Actor& a, Time now, const Settings& s, bool aimed) {
    auto& injury = a.injury;
    a.closePose = a.subtitle = false;
    if (injury.bleedUntil) {
        const int current = ENTITY::GET_ENTITY_HEALTH(p);
        const int remaining = injury.remainingHealth(now, current);
        if (!remaining) {
            a.unguard(p);
            a.leaveFloor(p);
            ENTITY::SET_ENTITY_HEALTH(p, 0, player, FALSE, FALSE);
            a.health = 0;
            return;
        }
        if (remaining < current) {
            ENTITY::SET_ENTITY_HEALTH(p, remaining, player, FALSE, FALSE);
            a.health = remaining;
        }
    }
    const bool arms = injury.arms() && s.arms;
    const bool crawl = injury.grounded(s);
    const bool panicDone = injury.panicUntil && now >= injury.panicUntil;
    if (injury.collapse(now, s.unconscious)) {
        if (!crawl) knockedOut(p, a);
        else {
            if (a.crawlActive) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
            a.crawlActive = false;
            a.crawlTried = false;
            a.nextFloor = 0;
        }
    } else if (panicDone && !crawl) {
        a.leaveFloor(p);
        a.nextFlee = now;
    }
    if (injury.awaken(now)) {
        if (!crawl && !PED::IS_PED_RAGDOLL(p)) clearCollapse(p, ENTITY::GET_ENTITY_HEALTH(p));
        pain(p, s);
        a.recovered = true;
        a.yielded = a.threatened = false;
        a.lastAim = a.nextSurrender = 0;
        a.nextFlee = a.nextFloor = 0;
    }
    if (injury.wake) {
        if (crawl) grounded(p, a, now, true);
        return;
    }
    if (arms && !injury.neck) restrictArms(player, p, a, now);
    if (injury.neck || injury.panicUntil) {
        const float d2 = distance2(pos(p), pos(player));
        a.closePose = (arms || injury.neck) && !crawl && d2 < 625.f &&
                      !PED::IS_PED_RAGDOLL(p) && !TASK::IS_PED_GETTING_UP(p);
        a.subtitle = injury.willCollapse && injury.panicUntil && injury.panicUntil - now <= 1700 && d2 <= 100.f;
        if (now >= a.nextGasp) {
            pain(p, s);
            if (injury.neck && s.pain && d2 <= 144.f) breath::gasp();
            a.nextGasp = now + (injury.neck ? 1150 : 1850);
        }
        if (crawl && !injury.neck) grounded(p, a, now, true);
        return;
    }
    if (injury.downUntil && now >= injury.downUntil) {
        injury.downUntil = 0;
        if (!crawl) a.leaveFloor(p);
        if (!s.movement && a.slowed) {
            PED::_FAKE_SET_PED_LOCO_INJURED(p, FALSE, 0.f);
            a.slowed = false;
        }
    }
    if (crawl || injury.downUntil) {
        grounded(p, a, now, crawl);
        const bool threatened = crawl && a.recovered && s.intimidation && aimed;
        if (threatened && !a.threatened) pain(p, s);
        a.threatened = a.yielded = threatened;
        return;
    }
    if (arms) a.closePose = distance2(pos(p), pos(player)) <= 625.f && PED::IS_PED_ON_FOOT(p) &&
                            !PED::IS_PED_RAGDOLL(p) && !TASK::IS_PED_GETTING_UP(p);
    if (s.movement && PED::IS_PED_ON_FOOT(p)) {
        PED::_FAKE_SET_PED_LOCO_INJURED(p, TRUE, injury.limp());
        PED::SET_PED_MOVE_RATE_OVERRIDE(p, injury.rate());
        a.slowed = true;
    }
    if (a.police && injury.canFight(s)) return;
    // Let an aimed weapon interrupt flight after a knockout. A renewed
    // threat never rerolls the ordinary group's resistance chance.
    if (a.recovered && s.intimidation && aimed && PED::IS_PED_ON_FOOT(p)) {
        if (!a.threatened) {
            if (PED::IS_PED_FLEEING(p)) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
            unarm(p);
            if (injury.arms() && s.arms) TASK::TASK_COWER(p, 1500, player, 0);
            else TASK::TASK_HANDS_UP(p, 1500, player, -1, 0);
        }
        a.yielded = a.threatened = true;
        return;
    }
    if (a.threatened) {
        a.threatened = a.yielded = false;
        a.nextFlee = now;
        a.nextSurrender = 0;
    }
    if (now >= a.nextFlee && !a.yielded && injury.hurt()) {
        if (!PED::IS_PED_RAGDOLL(p) && !TASK::IS_PED_GETTING_UP(p) && !PED::IS_PED_FLEEING(p) && PED::IS_PED_ON_FOOT(p))
            TASK::TASK_FLEE_PED(p, player, 0, 0);
        a.nextFlee = now + 4500;
    }
}
