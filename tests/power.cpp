#include "../src/superhero.hpp"
#include <cassert>
#include <cstdio>

namespace {
constexpr Ped player{1,1}, pedestrian{2,2}, driver{3,3};
constexpr Vehicle traffic{4,4}, own{5,5};
constexpr Hash gun = 0x63701876u;
uint64_t command, args[16], result[4];
int index = 0, shots = 0, ammo = 15, dots = 0;
bool ice[6]{}, blocked[6]{}, melee = false;
Vector3 rayEnd{};
template<typename T> void out(T value) { std::memcpy(result, &value, sizeof(value)); }
}

void nativeInit(uint64_t id) { command = id; index = 0; }
void nativePush64(uint64_t value) { args[index++] = value; }
void drawRect(float, float, float, float, uint32_t) { ++dots; }
void showNotification(const char*) {}
uint64_t* nativeCall() {
    std::fill(std::begin(result), std::end(result), 0);
    switch (command) {
        case 0xD1F0E9882BD42914ull: result[0] = args[0] != 0; break;
        case 0xE5D157829F6B52FEull:
            if (args[0] == driver.a) out(traffic);
            break;
        case 0xE152AEA6B1DF64D3ull: out(melee); break;
        case 0xED6802C6E75C1611ull: out(pedestrian); break;
        case 0x158C3F087DC97878ull: out(100); break;
        case 0x0FCD5772D974C514ull: out(blocked[args[0]]); break;
        case 0x9268240B607556B2ull: blocked[args[0]] = args[2] != 0; break;
        case 0xA848BFF0F7C2B682ull: out(ice[args[0]]); break;
        case 0x294E68AB82610485ull:
            assert(args[0] != player.a && args[0] != own.a);
            ice[args[0]] = args[2] != 0;
            break;
        case 0xA7E3A4AAB81B1688ull:
        case 0x126CE6A66E641EC1ull:
        case 0x5AF5C62EF7A407F0ull:
        case 0x26A8372BB81C7A4Full:
        case 0x2A060376D68F6D60ull:
        case 0x32F80E5ECB9E97D7ull:
        case 0xA7D6A859FDAD2D4Aull: break;
        case 0x4C80A64DFE011982ull:
        case 0xF5C1568E3496F097ull: out(1); break;
        case 0x465FE2ABC5781BB4ull:
            *reinterpret_cast<uint64_t*>(args[2]) = gun;
            out(1);
            break;
        case 0xCD94608B80152C74ull: out(25); break;
        case 0xAA86B93EC62DDFCEull: out(ammo); break;
        case 0xEE189281A02E1E0Full: ammo = static_cast<int>(args[3]); break;
        case 0xF467A691A6ACDFDFull: out(Vector3{0,-2,1}); break;
        case 0x6C660BB25792A0F9ull:
        case 0xBF1794B1E83F8039ull: out(Vector3{0,0,1}); break;
        case 0xA44F6468DBED263Full: out(Vector3{0,1,0}); break;
        case 0x5CE1AA79C886F927ull:
            std::memcpy(&rayEnd, args+2, sizeof rayEnd);
            out(1);
            break;
        case 0xAEF704E212175383ull:
            if (rayEnd.y >= 5.f) {
                *reinterpret_cast<uint64_t*>(args[1]) = 1;
                *reinterpret_cast<Vector3*>(args[2]) = {0,5,1};
                *reinterpret_cast<Entity*>(args[4]) = pedestrian;
            }
            out(2);
            break;
        case 0x3374F13934AF2850ull:
            *reinterpret_cast<float*>(args[2]) = .5f;
            *reinterpret_cast<float*>(args[3]) = .5f;
            out(1);
            break;
        case 0x389F90D37989AB34ull: ++shots; break;
        default: std::printf("Unexpected native %llx\n", command); std::abort();
    }
    return result;
}

int main() {
    realism::Actors actors;
    actors[pedestrian] = {};
    actors[driver] = {};
    realism::hero::Power power;
    auto step = [&](int time, bool pull = false) {
        for (auto& [p, a] : actors) a.lastSeen = time;
        return power.update(player, actors, time, pull);
    };
    power.toggle();
    assert(step(1000, true));
    assert(ice[2] && ice[4] && blocked[2] && !shots && ammo == 14);
    for (int t = 1100; t < 6000; t += 100) assert(!step(t, true));
    assert(shots == 0 && dots > 0 && ammo == 14);
    step(6000);
    assert(shots == 1 && !ice[2] && actors.at(pedestrian).impactWeapon == gun);
    step(6200);
    assert(ice[2]);
    melee = true;
    step(6300);
    assert(!ice[2]);
    step(6500);
    assert(ice[2]);
    assert(step(6600, true));
    power.toggle();
    assert(!ice[2] && !ice[4] && !blocked[2]);
    step(15000);
    assert(shots == 1 && !power.enabled());
    std::puts("Superhero: 5 m at 5 s, single impact, punch pause, cleanup and cancellation passed.");
}
