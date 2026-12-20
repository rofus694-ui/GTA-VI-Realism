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
    Injury wound;
    wound.mark(Hit::LeftLeg, true, 500, 30);
    assert(!wound.canCall(s) && wound.legs() == 1);
    assert(!wound.awaken(30499) && wound.awaken(30500));
    assert(wound.legs() == 1 && wound.canCall(s));
    wound.mark(Hit::Arm, false, 31000, 30);
    wound.mark(Hit::RightLeg, false, 31500, 30);
    assert(!wound.canCall(s) && wound.legs() == 2);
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
