#pragma once
#include "scene.hpp"
#include <cmath>

namespace realism::hero {
inline Vector3 add(Vector3 a, Vector3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline Vector3 sub(Vector3 a, Vector3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline Vector3 scale(Vector3 v, float factor) { return {v.x*factor, v.y*factor, v.z*factor}; }
inline float dot(Vector3 a, Vector3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vector3 direction(Vector3 angles, float unit) {
    const float pitch = angles.x * unit, yaw = angles.z * unit;
    return {-std::sin(yaw)*std::cos(pitch), std::cos(yaw)*std::cos(pitch), std::sin(pitch)};
}
inline Vector3 aim(Ped player, Vector3 camera) {
    // The camera's rotation units can vary by layer. Compare the two readings
    // with the player's direction and reject impossible radian values.
    const auto rot = CAM::GET_GAMEPLAY_CAM_ROT(2);
    const auto degrees = direction(rot, 0.01745329252f);
    if (std::abs(rot.z) > 6.29f || std::abs(rot.x) > 1.58f) return degrees;
    const auto radians = direction(rot, 1.f);
    auto facing = ENTITY::GET_ENTITY_FORWARD_VECTOR(player);
    auto shoulder = pos(player);
    shoulder.z += 0.55f;
    if (distance2(camera, shoulder) > 1.f) facing = sub(shoulder, camera);
    return dot(radians, facing) > dot(degrees, facing) ? radians : degrees;
}

struct Contact { Vector3 point{}; Entity entity{}; };
enum class Trace { Miss, Hit, Unknown };
inline Trace probe(Ped player, Vector3 from, Vector3 to, Contact& contact) {
    const int handle = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, -1, player, 7);
    alignas(16) uint64_t hit[2]{};
    alignas(16) Vector3 point{}, normal{};
    alignas(16) Entity entity{};
    const auto state = vh::invoke<int>(0xAEF704E212175383ull, handle, hit, &point, &normal, &entity, FALSE);
    if (state != 2) return Trace::Unknown;
    if (!(hit[0] & 255)) return Trace::Miss;
    contact = {point, entity};
    return Trace::Hit;
}

struct Round {
    Vector3 origin, forward;
    Hash weapon;
    Time start;
    float checked = 0;
    float nextProbe = 0;
    float traveled(Time now) const { return float(now - start) / 1000.f; }
    Vector3 at(float meters) const { return add(origin, scale(forward, meters)); }
};

inline void tracer(const Round& round, float meters) {
    // Draw the same world point from the current camera each frame.
    for (int i = 3; i >= 0; --i) {
        const auto point = round.at(std::max(0.f, meters - 0.045f*i));
        alignas(16) float x[4]{}, y[4]{};
        if (!GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(point, reinterpret_cast<Any>(x),
                reinterpret_cast<Any>(y)) || !(x[0] > 0 && x[0] < 1 && y[0] > 0 && y[0] < 1)) continue;
        const float h = i ? .003f : .0056f;
        const float w = h * .56f;
        drawRect(x[0]-w, y[0]-h, w*2, h*2, 0xFFA13F48);
        drawRect(x[0]-w*.5f, y[0]-h*.5f, w, h, i ? 0xFFBB6190 : 0xFFEFACFF);
    }
}

struct Hold {
    bool frozen = false;
    bool slowed = false;
    bool blocked = false;
    Time movingUntil = 0;
    Time seen = 0;
    Time nextStand = 0;
    int health = 0;

    void thaw(Entity e) {
        if (frozen) ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
        frozen = false;
    }
    void release(Entity e) {
        if (!exists(e)) return;
        thaw(e);
        if (slowed) PED::SET_PED_MOVE_RATE_OVERRIDE(e, 1.f);
        if (blocked) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, FALSE);
    }
    void pin(Entity e, Time now) {
        if (frozen || now < movingUntil || ENTITY::_IS_ENTITY_FROZEN(e)) return;
        ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
        frozen = true;
    }
};

inline bool triggerPressed() {
    DWORD foreground = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
    if (foreground != GetCurrentProcessId()) return false;
    VhPad pad{};
    return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 ||
           (getPadState(&pad) && pad.rightTrigger > 45);
}

class Power {
    std::map<Entity, Hold, ByHandle> holds;
    std::vector<Round> rounds;
    Time nextScan = 0, nextShot = 0;
    Ped punching{};
    bool triggerDown = false;
    bool active = false;

    void restrain(Ped player, const Actors& actors, Time now) {
        const auto ownCar = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
        if (auto it = holds.find(ownCar); it != holds.end()) {
            it->second.release(ownCar);
            holds.erase(it);
        }
        const Ped opponent = PED::IS_PED_IN_MELEE_COMBAT(player) ? PED::GET_MELEE_TARGET_FOR_PED(player) : Ped{};
        if (opponent.valid() && opponent != punching) {
            if (auto it = holds.find(opponent); it != holds.end() && exists(opponent)) {
                it->second.thaw(opponent);
                it->second.movingUntil = now + 140;
            }
        }
        punching = opponent;
        if (now < nextScan) return;
        nextScan = now + 70;
        for (auto& [p, a] : actors) {
            if (now - a.lastSeen > 600 || !exists(p) || p == player) continue;
            const auto car = PED::GET_VEHICLE_PED_IS_USING(p, FALSE);
            if (exists(car) && car != ownCar) {
                auto& traffic = holds[car];
                traffic.seen = now;
                traffic.pin(car, now);
            }
            if (car.valid()) continue;
            auto& hold = holds[p];
            hold.seen = now;
            const int hp = ENTITY::GET_ENTITY_HEALTH(p);
            if (hp < hold.health) {
                hold.thaw(p);
                hold.movingUntil = now + 125;
            }
            hold.health = hp;
            if (hp > 0 && now >= hold.movingUntil) {
                if (!hold.blocked && !PED::_GET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p)) {
                    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
                    hold.blocked = true;
                }
                if (!a.injury.hurt() && !PED::IS_PED_RAGDOLL(p) && now >= hold.nextStand) {
                    TASK::TASK_STAND_STILL(p, 1000);
                    hold.nextStand = now + 850;
                }
                PED::SET_PED_MOVE_RATE_OVERRIDE(p, .01f);
                hold.slowed = true;
            }
            hold.pin(p, now);
        }
        for (auto it = holds.begin(); it != holds.end();) {
            if (it->second.seen == now) { ++it; continue; }
            it->second.release(it->first);
            it = holds.erase(it);
        }
    }

    bool fire(Ped player, Time now, bool pressed) {
        if (!PED::IS_PED_ON_FOOT(player) || !WEAPON::IS_PED_ARMED(player, 6)) {
            triggerDown = false;
            return false;
        }
        const auto gun = equippedWeapon(player);
        if (!gun || gun == unarmed) return false;
        PLAYER::DISABLE_PLAYER_FIRING(static_cast<Any>(PLAYER::GET_PLAYER_INDEX()), TRUE);
        const bool pull = pressed && !triggerDown;
        triggerDown = pressed;
        if (!pull || now < nextShot || rounds.size() >= 24 || PED::IS_PED_SHOOTING(player)) return false;
        const auto type = WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(player, gun);
        const int ammo = type ? WEAPON::GET_PED_AMMO_BY_TYPE(player, type) : 0;
        if (ammo <= 0) return false;

        const auto camera = CAM::GET_GAMEPLAY_CAM_COORD();
        const auto end = add(camera, scale(aim(player, camera), 100.f));
        Contact point;
        const auto sight = probe(player, camera, end, point);
        if (sight == Trace::Unknown) return false;
        const auto destination = sight == Trace::Hit ? point.point : end;
        const auto center = pos(player);
        auto origin = PED::GET_PED_BONE_COORDS(player, static_cast<int>(tag("skel_r_hand")), Vector3{});
        if (!(distance2(origin, center) < 3.f) || distance2(origin, {}) < .001f)
            origin = add(center, {0,0,.5f});
        const float length = std::sqrt(distance2(origin, destination));
        if (!(length > .01f && length < 150.f)) return false;
        const auto forward = scale(sub(destination, origin), 1.f/length);
        rounds.push_back({origin, forward, gun, now, 0, std::min(.2f, length)});
        WEAPON::SET_PED_AMMO_BY_TYPE(player, type, ammo-1, 0);
        nextShot = now + 160;
        return true;
    }

    void travel(Ped player, Actors& actors, Time now) {
        std::erase_if(rounds, [&](Round& round) {
            const float distance = round.traveled(now);
            if (distance + .00001f >= round.nextProbe) {
                Contact contact;
                const auto hit = probe(player, round.at(round.checked), round.at(distance), contact);
                if (hit == Trace::Hit) {
                    const auto e = contact.entity;
                    if (auto it = holds.find(e); it != holds.end() && exists(e)) {
                        it->second.thaw(e);
                        it->second.movingUntil = now + 140;
                    }
                    if (auto it = actors.find(e); it != actors.end()) {
                        it->second.impactAt = now;
                        it->second.impactWeapon = round.weapon;
                    }
                    // Strike only the segment that the visible projectile reached.
                    const auto before = add(contact.point, scale(round.forward, -.09f));
                    const auto after = add(contact.point, scale(round.forward, .15f));
                    MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(before, after, 45, TRUE, round.weapon, player,
                                                           TRUE, 300.f, FALSE);
                    return true;
                }
                if (hit == Trace::Miss) round.checked = distance;
                round.nextProbe = distance + .2f;
            }
            if (distance >= 100.f) return true;
            tracer(round, distance);
            return false;
        });
    }
public:
    bool enabled() const { return active; }
    void stop() {
        for (auto& [entity, state] : holds) state.release(entity);
        holds.clear();
        rounds.clear();
        active = triggerDown = false;
        punching = {};
        nextScan = nextShot = 0;
    }
    void toggle() {
        if (active) stop();
        else active = true;
        showNotification(active ? "Superhero on" : "Superhero off");
    }
    bool update(Ped player, Actors& actors, Time now, bool pressed) {
        if (!active) return false;
        restrain(player, actors, now);
        travel(player, actors, now);
        return fire(player, now, pressed);
    }
};
}
