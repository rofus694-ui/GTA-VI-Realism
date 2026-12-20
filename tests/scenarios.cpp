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
bool fleeing = false, armed = true, found = false, climbing = false;
bool vulnerable = true, weaponsBlocked = false;
int hp = 90, interior = 0, level = 0, blackouts = 0, turns = 0, poses = 0, revived = 0;
uint32_t bone = 0;
}

BOOL nativeExists(uint64_t) { return TRUE; }
void nativeInit(uint64_t id) { current = id; next = 0; }
void nativePush64(uint64_t value) { args[next++] = value; }
uint64_t* nativeCall() {
    std::fill(std::begin(result), std::end(result), 0);
    switch (current) {
        case 0xD1F0E9882BD42914ull: result[0] = args[0] != 0; break;
        case 0x18AFB44582A4E077ull: result[0] = dead[args[0]]; break;
        case 0x6C660BB25792A0F9ull: break;
        case 0xF5C1568E3496F097ull: result[0] = args[0] == player.a && armed; break;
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
        case 0xD4284D0DB6C62766ull: level = static_cast<int>(args[2]); break;
        case 0xF7BC525D02CEA2CFull: case 0x3AF3ADE13DC2D490ull: break;
        case 0x773266317275327Cull: ++revived; break;
        case 0x158C3F087DC97878ull: result[0] = hp; break;
        case 0x742054EA53D89812ull: hp = static_cast<int>(args[2]); break;
        case 0x42615B6328A69F09ull: *reinterpret_cast<uint64_t*>(args[2]) = bone; result[0] = 1; break;
        case 0x153112DE9E89808Cull: break;
        case 0xF5B6A5D706FBD80Full: ++blackouts; break;
        case 0x74639FCA8E43717Cull: dead[args[0]] = false; break;
        case 0x0D0FFA028A20618Cull: result[0] = vulnerable; break;
        case 0x46F179E0F2F92ADDull: vulnerable = args[2] != 0; break;
        case 0x376D4AEC811ACEE7ull: result[0] = weaponsBlocked; break;
        case 0x40BE3B9CE6EC01B3ull: weaponsBlocked = args[3] != 0; break;
        case 0xB74019DCAC1734B0ull: result[0] = climbing; break;
        case 0x0A8CF4A1EE838F2Eull: case 0x4972AD4AA69BCBDBull: break;
        case 0x903113263CD8863Eull: assert(args[2] == 3 || args[2] == 4); ++poses; break;
        case 0x41A551CEC0BD72F7ull: result[0] = 10; break;
        case 0xA89B909E4BE89767ull: result[0] = interior; break;
        case 0xAD75FD1766BA5C1Dull: result[0] = found; break;
        case 0xEEACAC53A52DC2BFull: ++turns; break;
        case 0xA44F6468DBED263Full: break;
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
    settings.shotgun = false;
    a.injury.mark(realism::Hit::LeftLeg, true, 1000, 30, 45, 99);
    auto injury = [&](int time, bool aimed) {
        realism::updateInjury(player, civilian, a, time, settings, aimed);
    };
    injury(5999, true);
    assert(!blackouts && a.subtitle);
    injury(6000, true);
    assert(blackouts == 1 && a.injury.wake == 36000);
    injury(35999, true);
    assert(!hands && !flights);
    injury(36000, true);
    assert(a.threatened && a.yielded && hands == 1 && !flights);
    injury(36200, true);
    assert(hands == 1 && !flights);
    injury(36300, false);
    assert(flights == 1 && fleeing && !a.yielded && a.injury.left && limps);
    injury(36400, true);
    assert(hands == 2 && !fleeing && a.yielded);
    injury(36500, false);
    assert(flights == 2 && fleeing);
    a.injury.mark(realism::Hit::RightLeg, true, 37000, 30, 33, 99);
    injury(42000, false);
    injury(72000, false);
    assert(flights == 2 && !a.yielded && level == 5 && !fleeing && a.floor);
    injury(72400, true);
    assert(!cowers && !fleeing && a.threatened && level == 5);
    injury(73200, false);
    assert(!fleeing && !a.yielded && flights == 2);
    a.release(civilian);
    assert(level == 0);

    a = {};
    auto shotAt = [&](const char* part, int before, int after, int time) {
        a.health = before;
        hp = after;
        bone = realism::tag(part);
        realism::wound(player, civilian, a, after, settings, time, 0x63701876);
        injury(time, false);
    };
    shotAt("skel_spine3", 100, 94, 74000);
    assert(a.floor && !a.injury.wake && !a.injury.panicUntil && level == 5);
    injury(76499, false);
    assert(!fleeing && a.floor);
    injury(76500, false);
    assert(fleeing && !a.floor && level == 0 && revived);
    a = {};
    shotAt("skel_l_hand", 94, 50, 77000);
    assert(!a.injury.wake && a.injury.panicUntil == 82000 && weaponsBlocked);
    shotAt("skel_r_forearm", 50, 43, 78800);
    injury(82000, false);
    assert(a.injury.wake == 112000 && blackouts == 3);
    injury(112000, false);
    realism::pose(civilian, a);
    assert(poses == 2 && a.injury.leftArm && a.injury.rightArm);
    climbing = true;
    injury(112200, false);
    assert(!fleeing && a.nextFlee == 114200);
    climbing = false;
    a.release(civilian);
    assert(!weaponsBlocked);
    a = {};
    dead[2] = true;
    shotAt("skel_neck_1", 80, 0, 113000);
    assert(hp > 0 && !dead[2] && !vulnerable);
    injury(117999, false);
    realism::pose(civilian, a);
    assert(hp > 0 && poses == 4);
    injury(118000, false);
    assert(hp == 0 && vulnerable && a.health == 0);
    std::puts("Leg sides, floor recovery, arm guarding, climbing, delayed collapse and neck timer passed.");

    realism::Interview interview;
    interior = 45;
    dead[3] = false;
    seesPlayer[3] = seesPlayer[4] = true;
    nearby[first].police = true;
    auto survey = [&](int time, bool hold, bool seen, int stars, int previous) {
        for (auto& [p, entry] : nearby) entry.lastSeen = time;
        interview.survey(player, nearby, {}, time, time, hold, seen, false, false, stars, previous);
    };
    survey(1, true, true, 0, 0);
    armed = false;
    survey(200, false, false, 1, 0);
    assert(!interview.asking());
    survey(401, true, false, 2, 2);
    assert(!interview.asking());
    found = true;
    survey(600, true, false, 1, 0);
    assert(!interview.asking());
    found = false;
    armed = true;
    survey(800, true, false, 0, 0);
    survey(1000, false, false, 1, 0);
    assert(!interview.asking());
    armed = false;
    survey(1200, false, false, 1, 1);
    assert(interview.asking() && turns == 1);
    interview.key(VK_LEFT);
    survey(1400, false, false, 1, 1);
    assert(!interview.asking() && inquiries == 3);
    survey(1600, false, false, 1, 1);
    assert(inquiries == 3);
    assert(realism::directionPoint({}, {0.f, 1.f, 0.f}, -1).x == -34.f);
    assert(realism::directionPoint({}, {1.f, 0.f, 0.f}, 1).y == -34.f);
    interview = {};
    interview.survey(player, nearby, {}, 2000, 2000, false, false, true, false, 1, 0);
    assert(!interview.asking());
    armed = true;
    survey(3000, true, false, 1, 1);
    armed = false;
    survey(4500, false, false, 1, 1);
    assert(interview.asking());
    found = true;
    interview.key(VK_RIGHT);
    survey(4610, false, false, 1, 1);
    assert(!interview.asking() && inquiries == 3);
    std::puts("Police interview, active chase, direct sight, holstering and directional backup passed.");
    std::puts("Wake-up, repeated intimidation, injured flight and per-burst 50% reporting passed.");
    std::puts("Isolated hold-up, visual witnesses, anonymous shots, interrupted radio and existing chase passed.");
}
