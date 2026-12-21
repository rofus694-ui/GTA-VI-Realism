#pragma once
#include "scene.hpp"
#include "vehicle.hpp"
#include "interview.hpp"

namespace realism {
class Law {
    Reports radio;
    VehicleReports vehicles;
    Ped owner{}, isolatedVictim{};
    int previousWanted = -1;
    int deferred = 0;
    Time until = 0, lastShot = 0, nextSurvey = 0, nextCall = 0, nextAssist = 0, resumeAt = 0;
    bool shotPending = false;
    Time burst = 0;
    bool vehicleSession = false;
    Vector3 shotLocation{};
    Hash soundGroup = 0;
    Time investigateUntil = 0;
    bool guarding = false, suppressed = false;
    Ped lastTarget{};

    // Local defensive action and reporting are separate. A pending radio
    // call must not delay the response of the officer who saw the threat.
    static void respond(Ped player, Ped p, Actor& a, Time now, bool direct) {
        if (!PED::IS_PED_ON_FOOT(p)) return;
        const bool start = !a.defenseUntil || now >= a.defenseUntil;
        a.defenseUntil = now + 2500;
        if (start || (now >= a.nextCombat && !PED::IS_PED_IN_COMBAT(p, player))) {
            TASK::TASK_COMBAT_PED(p, player, 0, 0, 0, 0);
            a.nextCombat = now + 1800;
        }
        if ((direct || start) && (start || now >= a.nextBurst) && WEAPON::IS_PED_ARMED(p, 6) &&
            nativeExists(0xCE08AD99DBE913D0ull) && !PED::IS_PED_SHOOTING(p)) {
            TASK::_TASK_FORCE_FIRE_AT_ENTITY_WHILE_AIMING(p, player, 600, 0, FALSE);
            a.nextBurst = now + 1300;
        }
    }

    void release() {
        if (guarding && exists(owner)) PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(owner, FALSE);
        suppressed = guarding = false;
    }
    void close(bool broadcast, Time now) {
        release();
        if (broadcast && deferred > 0 && living(owner) && PLAYER::GET_PLAYER_WANTED_LEVEL(owner) < deferred)
            PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(owner, deferred);
        deferred = 0;
        until = 0;
        isolatedVictim = {};
        if (broadcast) resumeAt = now + 2000;
        radio.clear();
    }
    void defer(int level, Time when) {
        if (!guarding && previousWanted != 0) return;
        deferred = std::max(deferred, level);
        until = std::max(until, when);
        guarding = true;
    }

    void patrol(const Actors& actors, Time sample, Time now) {
        if (now >= investigateUntil) return;
        float best = 140.f * 140.f;
        Ped patrolOfficer{};
        for (auto& [p, a] : actors) {
            if (!a.police || a.defenseUntil > now || a.injury.hurt() || a.yielded || sample - a.lastSeen > 500 ||
                !living(p) || PED::IS_PED_IN_COMBAT(p, owner) || !PED::IS_PED_ON_FOOT(p)) continue;
            const float distance = distance2(pos(p), shotLocation);
            if (distance < best) {
                best = distance;
                patrolOfficer = p;
            }
        }
        if (patrolOfficer.valid()) {
            const bool longGun = soundGroup == tag("group_shotgun") || soundGroup == tag("group_rifle");
            TASK::TASK_GO_TO_COORD_ANY_MEANS(patrolOfficer, shotLocation, longGun ? 2.2f : 1.6f, Entity{}, FALSE, 0, -1.f);
            investigateUntil = 0;
        }
    }

    void assist(const Actors& actors, Time sample, Time now, int wanted) {
        if (wanted || guarding || now < nextAssist) return;
        // Check the cached officer list before querying each civilian's
        // combat state. Most crowds have nobody who could intervene.
        if (std::none_of(actors.begin(), actors.end(), [sample](const auto& entry) {
            const auto& a = entry.second;
            return a.police && sample - a.lastSeen <= 450 && !a.yielded && !a.injury.hurt();
        })) return;
        for (auto& [aggressor, a] : actors) {
            if (a.police || sample - a.lastSeen > 450 || !living(aggressor) ||
                !PED::IS_PED_IN_COMBAT(aggressor, owner) ||
                !ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(owner, aggressor, FALSE, FALSE) ||
                ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(aggressor, owner, FALSE, FALSE)) continue;
            for (auto& [p, other] : actors) {
                if (!other.police || other.defenseUntil > now || sample - other.lastSeen > 450 || !living(p) ||
                    other.injury.hurt() || other.yielded || PED::IS_PED_IN_COMBAT(p, owner)) continue;
                if (sees(p, aggressor, distance2(pos(p), pos(aggressor)))) {
                    TASK::TASK_COMBAT_PED(p, aggressor, 0, 0, 0, 0);
                    nextAssist = now + 8000;
                    return;
                }
            }
        }
    }

public:
    Interview interview;
    void reset(Actors& actors) {
        if (owner.valid()) {
            for (auto& [p, a] : actors) {
                a.defenseUntil = a.nextCombat = a.nextBurst = 0;
                a.isolatedUntil = a.nextPhoneCheck = 0;
            }
        }
        release();
        *this = {};
    }

    void update(Ped player, Ped target, Actors& actors, Time sample, Time now, const Settings& s, bool fired,
                int (*draw)() = roll) {
        owner = player;
        const int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(player);
        if (previousWanted < 0) previousWanted = wanted;
        const auto canCall = [&](Ped p) {
            auto it = actors.find(p);
            return living(p) && (it == actors.end() || it->second.injury.canCall(s));
        };
        const bool newBurst = fired && (!lastShot || sample - lastShot > 400);
        if (newBurst) burst = sample;
        if (fired) {
            lastShot = sample;
            shotPending = true;
            shotLocation = pos(player);
        }
        if (s.cars && wanted > 0 && !guarding) {
            if (!vehicleSession) {
                vehicles = {};
                vehicleSession = true;
            }
            vehicles.advance(now, [](Ped p) { return !exists(p) || living(p); });
        } else if (vehicleSession) {
            vehicles = {};
            vehicleSession = false;
        }
        // A new aim target bypasses the survey timer. Keep the usual
        // crowd sampling budget when there is no immediate threat.
        const bool newTarget = target.valid() && target != lastTarget;
        lastTarget = target;
        std::array<Ped, 16> responders{};
        size_t count = 0;
        if (sample >= nextSurvey || newBurst || newTarget ||
            (target.valid() && !guarding && previousWanted == 0 && wanted > 0)) {
            nextSurvey = sample + 140;
            const bool recentShot = lastShot && sample - lastShot < 800;
            const auto victim = actors.find(target);
            const auto origin = pos(player);
            const bool visibleWeapon = (victim != actors.end() || (s.defense && (recentShot || wanted || guarding))) &&
                WEAPON::IS_PED_ARMED(player, 6);
            const bool threat = visibleWeapon && victim != actors.end() && living(target) &&
                distance2(origin, pos(target)) <= (victim->second.police ? 3600.f : 100.f);
            const bool policeTarget = threat && victim->second.police;
            const bool robbery = threat && !policeTarget && s.witnesses;
            if (robbery && !recentShot) {
                if (isolatedVictim != target && actors.contains(isolatedVictim))
                    actors.at(isolatedVictim).isolatedUntil = 0;
                isolatedVictim = target;
            }
            if (recentShot) isolatedVictim = {};
            const auto car = vehicleSession ? PED::GET_VEHICLE_PED_IS_USING(player, FALSE) : Vehicle{};
            const uint64_t model = exists(car) ? modelOf(car) : 0;
            bool civilian = false, heard = false, caller = false, police = false;
            const bool armedSearch = s.defense && wanted > 0 && visibleWeapon && !guarding;
            if (threat || recentShot || model || guarding || armedSearch) {
                for (auto& [p, a] : actors) {
                    if (!a.police && !threat && !recentShot && !guarding) continue;
                    if (sample - a.lastSeen > 600 || !living(p)) continue;
                    const float d2 = distance2(origin, pos(p));
                    const bool identified = sees(p, player, d2);
                    if (model && a.police && identified && !a.injury.wake)
                        vehicles.see(model, p, now, s.delay);
                    if (s.defense && a.police && identified && d2 <= 3600.f && a.injury.canFight(s) &&
                        ((p == target && policeTarget) || (visibleWeapon && (recentShot || armedSearch)) ||
                         (visibleWeapon && a.defenseUntil > now)) && count < responders.size()) {
                        responders[count++] = p;
                    }
                    if (!a.injury.canCall(s)) continue;
                    if (s.sounds && shotPending && !identified && d2 <= s.hearing * s.hearing) {
                        heard = true;
                        if (a.heardBurst != burst) {
                            a.heardBurst = burst;
                            a.reportsSound = draw() < 50;
                        }
                        caller |= a.reportsSound;
                    }
                    if (a.police && (identified || (p == target && policeTarget))) {
                        police = true;
                        if (s.radio && (policeTarget || recentShot || robbery) &&
                            now >= resumeAt && (guarding || previousWanted == 0)) radio.see(p, now, s.delay);
                    } else if (!a.police && identified && p != isolatedVictim) {
                        civilian = true;
                    }
                }
            }
            if (civilian || (police && !s.radio)) {
                if (victim != actors.end()) victim->second.isolatedUntil = 0;
                if (guarding) close(true, now);
                else radio.clear();
                investigateUntil = 0;
            } else if (now >= resumeAt && police && radio.pending()) {
                defer(recentShot ? 3 : 1, now + 1400);
            } else if (now >= resumeAt && (robbery || (recentShot && (s.witnesses || heard)))) {
                if (robbery && !recentShot && !police) victim->second.isolatedUntil = now + 15000;
                defer(0, now + (robbery ? 4500 : 1600));
            }
            if (caller && !civilian && !police && now >= nextCall) {
                alignas(16) uint64_t equipped[2]{};
                WEAPON::GET_CURRENT_PED_WEAPON(player, reinterpret_cast<Any>(equipped), 0, FALSE);
                soundGroup = WEAPON::GET_WEAPONTYPE_GROUP(static_cast<Hash>(equipped[0]));
                investigateUntil = now + 12000;
                nextCall = now + 7000;
            }
            if (count) {
                interview = {};
                investigateUntil = 0;
            } else if (s.interviews)
                interview.survey(player, actors, origin, sample, now, threat && !policeTarget, police,
                                 recentShot, guarding, wanted, previousWanted);
            shotPending = false;
            if (!count && s.sounds && (!wanted || guarding)) patrol(actors, sample, now);
            if (!count && s.intervene && !fired && !threat && !interview.asking()) assist(actors, sample, now, wanted);
        }
        if (guarding) {
            deferred = std::max(deferred, wanted);
            const auto result = radio.advance(now, canCall);
            if (result == Outcome::Reported) {
                close(true, now);
            } else if (!radio.pending() && now >= until) {
                close(false, now);
            } else {
                if (!suppressed || wanted > 0) PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(player, TRUE);
                suppressed = true;
                if (wanted > 0) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player);
            }
        }
        for (size_t j = 0; j < count; ++j) {
            const auto p = responders[j];
            respond(player, p, actors.at(p), now, p == target || fired);
        }
        previousWanted = wanted;
    }
};
}
