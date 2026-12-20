#include "../src/law.hpp"
#include <cassert>
#include <cstdio>

namespace {
constexpr Ped player{1,1}, civilian{2,2}, first{3,3}, second{4,4};
uint64_t current = 0, args[16]{}, result[8]{};
int next = 0, wanted = 0, alerts = 0, clears = 0, inquiries = 0;
bool disabled = false, seesPlayer[5]{}, dead[5]{};
int chance = 49, rolls = 0;
int draw() { ++rolls; return chance; }
int hands = 0, cowers = 0, flights = 0, limps = 0;
bool fleeing = false;
}

BOOL nativeExists(uint64_t) { return FALSE; }
void nativeInit(uint64_t id) { current = id; next = 0; }
void nativePush64(uint64_t value) { args[next++] = value; }
uint64_t* nativeCall() {
    std::fill(std::begin(result), std::end(result), 0);
    switch (current) {
        case 0xD1F0E9882BD42914ull: result[0] = args[0] != 0; break;
        case 0x18AFB44582A4E077ull: result[0] = dead[args[0]]; break;
        case 0x6C660BB25792A0F9ull: break;
        case 0xF5C1568E3496F097ull: result[0] = args[0] == player.a; break;
        case 0xC7E07B7D44331FF4ull: result[0] = fleeing; break;
        case 0xE9500D321E10C3EDull: fleeing = false; break;
        case 0x865806EF0D154CE6ull: ++hands; break;
        case 0x716F71EAC14E0161ull: ++cowers; break;
        case 0x9202831602BAE8A5ull: ++flights; fleeing = true; break;
        case 0xA7167B7E74C34F7Eull: ++limps; break;
        case 0x5AF5C62EF7A407F0ull: break;
        case 0xF6740262543ACD06ull: result[0] = wanted; break;
        case 0xD2DC5E5303200848ull: result[0] = seesPlayer[args[0]]; break;
        case 0xC6E004E4798B2EC7ull: disabled = args[2] != 0; break;
        case 0x6D738559B1B46693ull: wanted = 0; ++clears; break;
        case 0x88C97E5E37D82C5Full: wanted = static_cast<int>(args[2]); ++alerts; break;
        case 0x9959D871B7A60E03ull: break;
        case 0x4C80A64DFE011982ull: result[0] = 1; break;
        case 0x8705C177A43BB734ull: ++inquiries; break;
        case 0x465FE2ABC5781BB4ull:
            *reinterpret_cast<uint64_t*>(args[2]) = 0x63701876;
            result[0] = 1;
            break;
        case 0xAE6600DA1235EB35ull: result[0] = realism::tag("group_pistol"); break;
        default: std::printf("Unexpected native %llx\n",current); std::abort();
    }
    return result;
}

int main() {
    realism::Law law;
    realism::Actors nearby;
    realism::Settings settings;
    settings.cars = false;
    auto tick = [&](int time, Ped target, bool shot) {
        for (auto& [p, a] : nearby) a.lastSeen = time;
        law.update(player, target, nearby, time, time, settings, shot, draw);
    };
    settings.intervene = true;
    nearby[civilian] = {};
    tick(1, {}, false); // no patrol, so no combat queries for the crowd
    settings.intervene = false;
    law.reset();
    seesPlayer[2] = true;
    tick(1, civilian, false);
    assert(disabled);
    tick(201, {}, false);
    assert(disabled && !alerts);
    tick(5000, {}, false);
    assert(!disabled && !wanted);
    law.reset();
    nearby[first].police = true;
    nearby[second].police = true;
    seesPlayer[3] = seesPlayer[4] = true;
    tick(5100, first, true);
    assert(!disabled);
    nearby.erase(civilian);
    tick(5300, first, true);
    assert(disabled);
    dead[3] = dead[4] = true;
    tick(5400, {}, false);
    tick(10500, {}, false);
    assert(!wanted && !disabled && !alerts);
    law.reset();
    dead[3] = dead[4] = false;
    tick(11000, first, true);
    dead[3] = true;
    tick(15999, {}, false);
    assert(!wanted && disabled);
    tick(16000, {}, false);
    assert(wanted == 3 && !disabled && alerts == 1);
    law.reset();
    tick(18000, second, true);
    tick(23000, second, false);
    assert(wanted == 3 && !disabled && !clears);
    law.reset();
    wanted = 0;
    seesPlayer[4] = false;
    rolls = 0;
    chance = 50;
    tick(23400, {}, true);
    tick(23550, {}, true);
    assert(rolls == 1 && inquiries == 0 && disabled);
    chance = 49;
    tick(24000, {}, true);
    assert(rolls == 2);
    assert(inquiries == 1 && disabled);
    tick(26500, {}, false);
    assert(!wanted && !disabled);
    // At 5% speed a recent witness must still count, and five real
    // seconds must not expire an officer's five game-second radio call.
    law.reset();
    seesPlayer[4] = true;
    nearby[second].lastSeen = 50000;
    law.update(player, second, nearby, 50000, 30000, settings, true, draw);
    assert(disabled);
    nearby[second].lastSeen = 55000;
    law.update(player, {}, nearby, 55000, 30250, settings, false);
    assert(disabled && !wanted);
    nearby[second].lastSeen = 150000;
    law.update(player, {}, nearby, 150000, 35000, settings, false);
    assert(!disabled && wanted == 3 && alerts == 2);
    law.reset();
    wanted = 0;
    nearby.clear();
    nearby[civilian] = {};
    nearby[second].police = true;
    seesPlayer[2] = seesPlayer[4] = false;
    chance = 50;
    rolls = 0;
    tick(160000, {}, true);
    tick(160150, {}, true);
    assert(rolls == 2 && inquiries == 1);
    seesPlayer[2] = true;
    tick(161000, {}, true);
    assert(rolls == 3 && !disabled);
    settings.sounds = false;
    tick(162000, {}, true);
    assert(rolls == 3);

    realism::Actor a;
    settings.pain = false;
    a.injury.mark(realism::Hit::LeftLeg, true, 1000, 30);
    auto injury = [&](int time, bool aimed) {
        realism::updateInjury(player, civilian, a, time, settings, aimed);
    };
    injury(30999, true);
    assert(!hands && !flights);
    injury(31000, true);
    assert(a.threatened && a.yielded && hands == 1 && !flights);
    injury(31200, true);
    assert(hands == 1 && !flights);
    injury(31300, false);
    assert(flights == 1 && fleeing && !a.yielded && a.injury.left && limps);
    injury(31400, true);
    assert(hands == 2 && !fleeing && a.yielded);
    injury(31500, false);
    assert(flights == 2 && fleeing);
    a.injury.mark(realism::Hit::RightLeg, true, 32000, 30);
    injury(62000, false);
    assert(flights == 3 && !a.yielded);
    injury(62400, true);
    assert(cowers == 1 && !fleeing);
    settings.intimidation = false;
    injury(62500, true);
    assert(fleeing && !a.yielded);
    std::puts("Wake-up, repeated intimidation, injured flight and per-burst 50% reporting passed.");
    std::puts("Isolated hold-up, visual witnesses, anonymous shots, interrupted radio and existing chase passed.");
}
