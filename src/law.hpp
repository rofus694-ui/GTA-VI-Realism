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
    bool guarding = false;

    void release() {
        if (guarding && exists(owner)) PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(owner, FALSE);
        guarding = false;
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
            if (!a.police || a.injury.hurt() || a.yielded || sample - a.lastSeen > 500 ||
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
                if (!other.police || sample - other.lastSeen > 450 || !living(p) ||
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
    void reset() {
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
        if (sample >= nextSurvey || newBurst || (target.valid() && !guarding && previousWanted == 0 && wanted > 0)) {
            nextSurvey = sample + 140;
            const bool recentShot = lastShot && sample - lastShot < 800;
            const auto victim = actors.find(target);
            const auto origin = pos(player);
            const bool threat = victim != actors.end() && living(target) &&
                WEAPON::IS_PED_ARMED(player, 6) && distance2(origin, pos(target)) <= 100.f;
            const bool policeTarget = threat && victim->second.police;
            const bool robbery = threat && !policeTarget && s.witnesses;
            if (robbery && !recentShot) isolatedVictim = target;
            if (recentShot) isolatedVictim = {};
            const auto car = vehicleSession ? PED::GET_VEHICLE_PED_IS_USING(player, FALSE) : Vehicle{};
            const uint64_t model = exists(car) ? modelOf(car) : 0;
            bool civilian = false, heard = false, caller = false, police = false;
            if (threat || recentShot || model || guarding) {
                for (auto& [p, a] : actors) {
                    if (sample - a.lastSeen > 600 || !living(p)) continue;
                    const float d2 = distance2(origin, pos(p));
                    const bool identified = sees(p, player, d2);
                    if (model && a.police && identified && !a.injury.wake)
                        vehicles.see(model, p, now, s.delay);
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
                if (guarding) close(true, now);
                else radio.clear();
                investigateUntil = 0;
            } else if (now >= resumeAt && radio.pending()) {
                defer(recentShot ? 3 : 1, now + 1400);
            } else if (now >= resumeAt && (robbery || (recentShot && (s.witnesses || heard)))) {
                if (robbery && !recentShot && !police) victim->second.isolated = true;
                defer(0, now + (robbery ? 4500 : 1600));
            }
            if (caller && !civilian && !police && now >= nextCall) {
                alignas(16) uint64_t equipped[2]{};
                WEAPON::GET_CURRENT_PED_WEAPON(player, reinterpret_cast<Any>(equipped), 0, FALSE);
                soundGroup = WEAPON::GET_WEAPONTYPE_GROUP(static_cast<Hash>(equipped[0]));
                investigateUntil = now + 12000;
                nextCall = now + 7000;
            }
            if (s.interviews)
                interview.survey(player, actors, origin, sample, now, threat && !policeTarget, police,
                                 recentShot, guarding, wanted, previousWanted);
            shotPending = false;
            if (s.sounds && (!wanted || guarding)) patrol(actors, sample, now);
            if (s.intervene && !fired) assist(actors, sample, now, wanted);
        }
        if (guarding) {
            deferred = std::max(deferred, wanted);
            const auto result = radio.advance(now, canCall);
            if (result == Outcome::Reported) {
                close(true, now);
            } else if (!radio.pending() && now >= until) {
                close(false, now);
            } else {
                PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(player, TRUE);
                if (wanted > 0) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player);
            }
        }
        previousWanted = wanted;
    }
};
}
