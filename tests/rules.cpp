#include "../src/vehicle.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace realism;
    constexpr Ped first{11, 12}, second{33, 34};
    Reports calls;
    bool aliveA = true, aliveB = true;
    auto alive = [&](Ped p) { return p == first ? aliveA : aliveB; };
    calls.see(first, 100, 5);
    calls.see(first, 300, 5);
    calls.see(second, 1500, 5);
    assert(calls.advance(5099, alive) == Outcome::Waiting);
    aliveA = false;
    assert(calls.advance(5100, alive) == Outcome::Waiting);
    assert(calls.advance(6500, alive) == Outcome::Reported);
    assert(!calls.pending());
    calls.see(first, 7000, 5);
    calls.see(second, 7000, 5);
    aliveB = false;
    assert(calls.advance(11999, alive) == Outcome::Interrupted);
    assert(!calls.pending());
    Settings s;
    for (int roll = 0; roll < 100; ++roll) {
        assert(!resists(s, false, 5, roll));
        assert(resists(s, true, 3, roll) == (roll < 10));
        assert(resists(s, true, 4, roll) == (roll < 50));
    }
    assert(classify(0x34C53E77u) == Hit::Head);
    assert(classify(0x364E7F26u) == Hit::RightLeg);
    assert(classify(0x216B0232u) == Hit::Neck && classify(0x5F057D66u) == Hit::Neck);
    assert(!limbMask(tag("skel_neck2")) && !limbMask(tag("skel_head")));
    assert(limbMask(tag("skel_l_upperarm")) == (1ull << 5));
    assert(limbMask(tag("skel_r_forearm")) == (1ull << 7));
    assert(limbMask(tag("skel_r_thigh")) == (1ull << 14));
    assert(limbMask(tag("skel_l_calf")) == (1ull << 10));
    assert(s.heroKey == 0x71 && allowedKey(s.heroKey) && allowedKey('P') && !allowedKey(VK_INSERT));
    assert(classify(tag("skel_r_finger12")) == Hit::RightArm);
    assert(classify(tag("skel_l_hand")) == Hit::LeftArm);
    assert(classify(tag("skel_r_toe0")) == Hit::RightLeg);
    assert(classify(tag("skel_l_foot")) == Hit::LeftLeg);
    for (int n = 0; n < 100; ++n) {
        Injury yellow;
        yellow.mark(Hit::LeftLeg, true, 1000, 30, 40, 99, n, s.blackout);
        assert(yellow.willCollapse == (n < 35) && !yellow.collapse(5999));
        assert(yellow.collapse(6000) == (n < 35));
        assert(yellow.left && !yellow.right && (yellow.wake != 0) == (n < 35));
        yellow.awaken(36000);
        yellow.mark(Hit::RightLeg, true, 37000, 30, 20, 99, 99, s.blackout);
        assert(yellow.grounded(s) && yellow.collapse(42000));
    }
    for (int seconds = 9; seconds <= 21; ++seconds) {
        const auto duration = 1000ull * std::clamp(seconds, 10, 20);
        Injury body, head;
        body.mark(Hit::LeftArm, true, 500, seconds, 50, 90, 0, 100);
        assert(body.collapse(5500));
        assert(body.wake == 5500 + duration);
        assert(!body.awaken(body.wake - 1) && body.awaken(body.wake));
        head.mark(Hit::Head, true, 500, seconds, 50, 90, 0, 100);
        assert(head.wake == 500 + duration);
    }
    assert(s.statusKey() == VK_F6);
    s.heroKey = VK_F6;
    assert(s.statusKey() == VK_F7);
    Injury neck;
    neck.startNeck(2000);
    neck.startNeck(5500);
    assert(neck.remainingHealth(6999, 23) == 23 && !neck.canCall(s));
    assert(!neck.due(6999) && neck.due(7000) && neck.remainingHealth(7000, 100) == 0);
    Injury wound;
    wound.mark(Hit::LeftLeg, true, 500, 30, 55, 90, 0, 35);
    assert(!wound.canCall(s) && wound.legs() == 1 && !wound.wake);
    wound.mark(Hit::LeftLeg, true, 1500, 30, 45, 80, 0, 35);
    assert(!wound.collapse(5499) && wound.collapse(5500));
    assert(!wound.awaken(25499) && wound.awaken(25500));
    assert(wound.legs() == 1 && wound.canCall(s) && wound.rate() == 0.55f);
    wound.mark(Hit::RightArm, false, 36000, 30, 40, 90, 0, 35);
    wound.mark(Hit::LeftArm, false, 36200, 30, 39, 35, 0, 35);
    assert(wound.leftArm && wound.rightArm && !wound.bleedUntil);
    wound.mark(Hit::RightLeg, false, 36500, 30, 38, 34, 0, 35);
    assert(!wound.canCall(s) && wound.legs() == 2);
    assert(wound.remainingHealth(42500, 38) == 19 && wound.remainingHealth(48500, 38) == 0);
    wound.startNeck(44500);
    assert(wound.bleedUntil == 49500 && wound.neck && !wound.downUntil);
    Injury light;
    light.mark(Hit::Other, false, 200, 30, 98, 99, 0, 35);
    float speed = light.rate(), limp = light.limp();
    light.mark(Hit::Other, false, 300, 30, 92, 99, 0, 35);
    assert(!light.wake && !light.panicUntil && light.downUntil == 2800);
    assert(light.rate() < speed && light.limp() > limp);
    Injury out;
    out.mark(Hit::Head, true, 200, 30, 50, 90, 0, 35);
    out.mark(Hit::LeftLeg, false, 5500, 30, 48, 90, 0, 35);
    out.mark(Hit::RightLeg, false, 6500, 30, 46, 90, 0, 35);
    assert(out.awaken(30200) && out.legs() == 2);
    heat::Record r{};
    r.count = r.marker = 1;
    r.capacity = 6;
    r.used = 2;
    r.tier = heat::tiers.front();
    r.description[0] = 123;
    r.vehicle = 0x01A1AE9AB2380F78ull;
    const auto car = r.vehicle;
    assert(!heat::forget(&r, car));
    r.signature = 0x6B1418B5;
    assert(!heat::forget(&r, car + 1));
    assert(heat::forget(&r, car) && !r.vehicle && r.description[0] == 123 && r.tier == heat::tiers.front());
    VehicleReports vehicles;
    vehicles.see(car, second, 100, 5);
    aliveB = true;
    vehicles.advance(5100, alive);
    assert(vehicles.known(car));
    vehicles.see(car, first, 5200, 5);
    assert(!vehicles.calls.pending());
    std::puts("Radio timing, surrender, injuries and isolated vehicle record checks passed.");
}
