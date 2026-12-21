// Included by scene.hpp inside namespace realism.
inline void pain(Ped p, const Settings& s) {
    if (s.pain && nativeExists(0xFC75A31343651E99ull)) AUDIO::PLAY_PAIN(p, 1, 1.f, FALSE, FALSE);
}

// Use a single deadline for the entire blackout. The game's knockout
// task can set health to 10 and resume on its own schedule. A bounded
// relax request leaves ordinary damage processing alone.
inline void sleepUntilWake(Ped p, Actor& a, Time now, bool crawl) {
    if (crawl) ground::preload(now);
    if (!PED::IS_PED_ON_FOOT(p) && PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) return;
    if (!a.sleeping) {
        a.motion.stop(p);
        a.protectReaction(p);
        a.sleeping = true;
        a.nextWakeCheck = 0;
        if (!PED::IS_PED_RAGDOLL(p)) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        ground::hold(p, a);
    }
    if (now < a.nextWakeCheck) return;
    const bool begin = !a.nextWakeCheck;
    a.nextWakeCheck = now + 300;
    if (PED::IS_PED_RAGDOLL(p) || (!begin && !ground::upright(p, a))) return;
    const auto remaining = static_cast<int>(a.injury.wake - now);
    if (remaining > 100 && ground::relax(p, remaining)) {
        a.sleepPhysics = true;
        a.nextWakeCheck = now + 750;
    }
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
    a.lastWound = now;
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
        // Only the initial head/neck reaction may intercept a lethal
        // hit. Never resurrect a downed or recovered NPC on follow-up damage.
        if (a.recovered || injury.wake || (!head && !neck) || !nativeExists(0x74639FCA8E43717Cull)) return;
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
        const bool falling = PED::IS_PED_RAGDOLL(p) != FALSE;
        a.neckLow = falling || injury.wake || injury.grounded(s) || ground::posture(p, a) == 0;
        a.motion.stop(p);
        a.unlimit(p);
        a.leaveFloor(p);
        injury.startNeck(now);
        a.sleeping = a.sleepPhysics = false;
        a.nextGasp = a.nextHold = 0;
        // Don't disable physics, force an upright revival, or clear a
        // live fall. The neck task should blend into the current posture.
        // Later hits remain lethal, even during the neck reaction.
        a.protectReaction(p);
        unarm(p);
        if (!falling && !a.neckLow && PED::IS_PED_ON_FOOT(p))
            TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        logLine("GTA VI Realism: neck reaction started. Deadline 5000 game ms.");
        a.poseStart = a.poseProbe = 0;
        a.poseVariant = 0;
        a.poseVerified = false;
        return;
    }

    // Marker colors aren't exposed. Ignore a stale knockout flag after waking.
    const bool ko = PED::WAS_PED_KNOCKED_OUT(p) != FALSE;
    const bool critical = hp <= 30 || a.health - hp >= 40 || (ko && !a.knocked);
    a.knocked = ko;
    const bool reacting = injury.panicUntil || injury.wake;
    const bool bothBefore = injury.grounded(s);
    const int chance = critical && !reacting && !injury.firstCriticalSeen && !head ? draw() : 99;
    if (hit == Hit::LeftArm || hit == Hit::RightArm) {
        injury.noteArm(hit, part);
        a.poseStart = a.poseProbe = 0;
        a.poseVariant = 0;
        a.poseVerified = false;
    }
    injury.mark(hit, critical, now, hp, injury.hits >= 3 ? draw() : 99, chance, s.blackout);
    const bool both = injury.grounded(s);
    if (both && !bothBefore) {
        a.nextFloor = a.nextFall = 0;
        ground::preload(now);
        logLine("GTA VI Realism: both leg sides recorded. Blocking standing recovery.");
    }
    if (reacting) return;
    if (injury.wake) {
        pain(p, s);
        // The per-frame update enters sleep once, including head hits.
    } else if (injury.panicUntil) {
        unarm(p);
        // Keep an existing hit reaction. Standing cower and revive tasks
        // were snapping downed actors upright in the middle of a fall.
        if (!both && !a.floor && !PED::IS_PED_RAGDOLL(p) && PED::IS_PED_ON_FOOT(p)) {
            if (ko) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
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

inline void updateInjury(Ped player, Ped p, Actor& a, Time now, const Settings& s, bool aimed) {
    auto& injury = a.injury;
    a.closePose = a.subtitle = false;
    if (injury.bleedUntil) {
        const int current = ENTITY::GET_ENTITY_HEALTH(p);
        const int remaining = injury.remainingHealth(now, current);
        if (!remaining) {
            a.endReaction(p);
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
    if (!injury.collapse(now) && panicDone && !crawl) {
        a.leaveFloor(p);
        a.nextFlee = now;
    }
    if (injury.awaken(now)) {
        // Release sleep before dispatching any recovery task. Never call
        // REVIVE_INJURED_PED or restore HP on a surviving actor.
        a.leaveFloor(p);
        a.endSleep(p);
        a.nextFall = a.nextWakeCheck = 0;
        if (!crawl) a.endReaction(p);
        pain(p, s);
        a.recovered = true;
        a.poseStart = a.poseProbe = 0;
        a.poseVariant = 0;
        a.poseVerified = false;
        a.yielded = a.threatened = false;
        a.lastAim = a.nextSurrender = 0;
        a.nextFlee = a.nextFloor = 0;
    }
    if (injury.wake) {
        sleepUntilWake(p, a, now, crawl);
        return;
    }
    if (arms && !injury.neck) restrictArms(player, p, a, now);
    if (injury.neck || injury.panicUntil) {
        const float d2 = distance2(pos(p), pos(player));
        const bool physics = PED::IS_PED_RAGDOLL(p) != FALSE;
        if (injury.neck) {
            a.protectReaction(p);
            if (physics) {
                a.neckLow = true;
                if (a.motion.dict) a.motion.stop(p);
                ground::stream(ground::lying[0].dict, now);
            } else if (PED::IS_PED_ON_FOOT(p) || !PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) {
                if (!a.motion.dict) {
                    const int posture = ground::posture(p, a);
                    if (posture >= 0) a.neckLow = posture == 0;
                }
                const bool playing = a.neckLow ?
                    ground::animate(p, a, now, Reaction::NeckDown, ground::lying) :
                    ground::animate(p, a, now, Reaction::NeckStanding, ground::standing);
                if (!playing && !a.neckLow) {
                    // Hold only while waiting or using hand targets. Never
                    // issue a competing task on top of a playing clip.
                    if (now >= a.nextHold && !TASK::IS_PED_GETTING_UP(p)) {
                        const int duration = static_cast<int>(std::min<Time>(injury.bleedUntil - now, 900));
                        TASK::TASK_STAND_STILL(p, duration);
                        a.nextHold = now + 800;
                    }
                    a.closePose = d2 < 900.f;
                }
            }
        } else a.closePose = d2 < 900.f && arms && !crawl && !physics && !TASK::IS_PED_GETTING_UP(p);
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
        if (arms) a.limit(p, .94f);
        const float severity = arms ? (injury.leftArm && injury.rightArm ? .93f : .76f) : 0.f;
        PED::_FAKE_SET_PED_LOCO_INJURED(p, TRUE, std::max(severity, injury.limp()));
        PED::SET_PED_MOVE_RATE_OVERRIDE(p, arms ? std::min(.55f, injury.rate()) : injury.rate());
        a.slowed = true;
    }
    if (a.police && injury.canFight(s)) return;
    // Let an aimed weapon interrupt flight after a knockout. A renewed
    // threat never rerolls the ordinary group's resistance chance.
    if (a.recovered && s.intimidation && aimed && PED::IS_PED_ON_FOOT(p)) {
        if (!a.threatened) {
            if (PED::IS_PED_FLEEING(p)) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
            unarm(p);
            if (arms) TASK::TASK_STAND_STILL(p, 1500);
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
