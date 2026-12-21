#include "../src/superhero.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace realism::hero;
namespace {
constexpr float original = 1.f / 30.f;
float script = 1.f, effective = 1.f, step = original, rate = 1.f;
bool lockWorld = false, rejectPlayer = false;
int calls = 0, writes = 0;
uint64_t command, args[20], result;
uint64_t coords[2]{};
Vector3 location{}, velocity{};
int pushes = 0;
float assistValue = 0.f;
constexpr Ped user{10,11};
bool onFoot = true;
MoveSlot testSlot{1.f,0};
struct FakeMotion {
    uintptr_t image = 1;
    MoveSlot* resolve(Ped p) const { assert(p == user); return &testSlot; }
};
unsigned int count = 0;

float argument(unsigned int n) {
    float x;
    std::memcpy(&x, &args[n], sizeof x);
    return x;
}

void restored(const Power& power) {
    assert(!power.enabled() && step == original);
    assert(script == 1.f && effective == 1.f && rate == 1.f);
}

// Optional read-only layout test on a locally supplied game image.
// Map it as non-executable data. Never load the game or run its code.
void verifyImage(const wchar_t* path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    assert(file != INVALID_HANDLE_VALUE);
    HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
    assert(mapping != nullptr);
    void* view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    assert(view != nullptr);
    const auto layout = Timing::locate(reinterpret_cast<uintptr_t>(view));
    assert(layout.minimum && *layout.minimum == original && *layout.script == 1.f);
    assert(PlayerMotion::locate(reinterpret_cast<uintptr_t>(view)).image != 0);
    UnmapViewOfFile(view);
    CloseHandle(mapping);
    CloseHandle(file);
    std::puts("Read-only verification of the game timer, player clock and movement layouts passed.");
}
}

void nativeInit(uint64_t id) { command = id; count = 0; }
void nativePush64(uint64_t value) { assert(count < 20); args[count++] = value; }
void showNotification(const char*) {}
void logLine(const char*) {}
uint64_t* nativeCall() {
    ++calls;
    result = 0;
    switch (command) {
        case 0x4C80A64DFE011982ull: result = onFoot; break;
        case 0xD464F8E521B3E7B4ull: result = 1; break;
        case 0xD3F03E97A81BA832ull:
        case 0xE890D75D3AD79003ull:
        case 0xA7E3A4AAB81B1688ull:
        case 0xB68DFF497791C813ull:
        case 0xFF5F4068312543A6ull:
        case 0x0E3B205C046D5EFDull:
        case 0xB74019DCAC1734B0ull:
        case 0x0A8CF4A1EE838F2Eull:
        case 0xED6A4B3D621CD89Cull:
        case 0x0D0FF113D58B1E2Aull: break;
        case 0x95BE623A0D24F67Eull:
            assert(args[0] == user.a && args[1] == user.b);
            std::memcpy(coords, &velocity, sizeof velocity);
            return coords;
        case 0xCCC0F63B0EA170A2ull:
            assert(args[0] == user.a && args[1] == user.b && args[2] == 1 && argument(4) == 0.f);
            assistValue = argument(3);
            assert(assistValue >= 0.f && assistValue <= 1.6f * 5.f);
            ++pushes;
            break;
        case 0x6C660BB25792A0F9ull:
            std::memcpy(coords, &location, sizeof location);
            return coords;
        case 0x5AF5C62EF7A407F0ull:
            assert(args[0] == user.a && args[1] == user.b);
            testSlot.rate = argument(2);
            testSlot.enabled = 1;
            break;
        case 0xA61F8F084BE6748Aull:
            assert(args[0] == user.a && args[1] == user.b);
            testSlot.enabled = 0;
            break;
        case 0xAF7AB7A9697D509Full:
            assert(count == 1);
            ++writes;
            if (!lockWorld) script = effective = argument(0);
            break;
        case 0x3D2CC1941DB023F0ull:
            assert(count == 1 && args[0] == 0);
            std::memcpy(&result, &rate, sizeof rate);
            break;
        case 0xB916583434FD0762ull:
            assert(count == 2 && args[0] == 0);
            assert(argument(1) == 1.f || effective * argument(1) == 1.f);
            ++writes;
            if (!rejectPlayer) rate = argument(1);
            break;
        default:
            // No firing override, synthetic shots, ammo edits, raycasts,
            // NPC task changes or freezes are allowed from Superhero.
            std::abort();
    }
    return &result;
}

int wmain(int argc, wchar_t** argv) {
    if (argc > 1) verifyImage(argv[1]);
    for (const float normal : {1.6f, 4.5f, 7.f}) {
        for (const float factor : {slow, .25f, 1.f}) {
            Pace pace{};
            Vector3 position{};
            for (int i = 0; i < 80; ++i) {
                pace.observe(position, 1000 + i * 33ull, normal, playerRate);
                assert(pace.rate >= 1.f && pace.rate <= playerRate);
                position.x += .033f * normal * factor * pace.rate;
            }
            assert(std::abs(pace.speed - normal) < .02f);
            assert(std::abs(factor * pace.rate - 1.f) < .02f);
            pace.observe(position, 3700, normal, playerRate);
            pace.observe(position, 3820, normal, playerRate);
            assert(pace.rate == 1.f);
        }
    }
    std::puts("Walking, running, sprinting, full-speed and stopped movement simulations passed.");
    Power power;
    power.connect(Timing::locate(0));
    power.toggle();
    assert(calls == 0);
    restored(power);
    power.connect({&script, &effective, &step});
    power.toggle();
    assert(power.enabled() && effective == .05f && effective * rate == 1.f);
    assert(step <= slow / 120.f && writes == 2);
    const int initial = calls;
    for (int i = 0; i < 10000; ++i) power.update();
    assert(calls == initial + 10000 && writes == 2);
    power.toggle();
    restored(power);
    const int idle = calls;
    power.stop();
    power.update();
    assert(calls == idle);

    // Normal reset, game lock, missing player, and another time effect.
    power.toggle();
    script = effective = rate = 1.f;
    power.update();
    assert(power.enabled() && rate == playerRate && effective == slow);
    power.stop();
    restored(power);
    lockWorld = true;
    power.toggle();
    restored(power);
    lockWorld = false;
    rejectPlayer = true;
    power.toggle();
    restored(power);
    rejectPlayer = false;
    rate = -1.f;
    power.toggle();
    assert(!power.enabled() && step == original && script == 1.f && rate == -1.f);
    rate = 1.f;
    effective = .25f;
    power.toggle();
    assert(!power.enabled() && effective == .25f && script == 1.f && rate == 1.f);
    effective = 1.f;

    // Leave preexisting fine timing alone. Do not undo a later owner's settings.
    step = .0001f;
    power.toggle();
    assert(power.enabled() && step == .0001f);
    power.stop();
    assert(step == .0001f);
    step = original;
    power.toggle();
    script = effective = .4f;
    power.update();
    assert(!power.enabled() && script == .4f && rate == 1.f && step == original);
    script = effective = 1.f;
    power.toggle();
    rate = 1.5f;
    step = .01f;
    power.update();
    assert(!power.enabled() && rate == 1.5f && script == 1.f && step == .01f);
    rate = 1.f;
    step = std::numeric_limits<float>::quiet_NaN();
    power.toggle();
    assert(!power.enabled() && script == 1.f);
    step = original;
    for (int i = 0; i < 100; ++i) {
        power.toggle();
        assert(power.enabled());
        power.stop();
        restored(power);
    }
    std::puts("Superhero timing, gunfire passthrough, bounded calls, conflicts and cleanup passed.");
    MovementControl<FakeMotion> movement;
    auto walk = [&](uint64_t ms) {
        movement.update(user, ms, playerRate);
        location.x += .008f;
        movement.update(user, ms + 100, playerRate);
    };
    walk(1000);
    assert(testSlot.enabled && testSlot.rate > 1.f);
    onFoot = false;
    movement.update(user, 1230, playerRate);
    assert(!testSlot.enabled && testSlot.rate == 1.f);
    onFoot = true;
    walk(1400);
    assert(testSlot.enabled && testSlot.rate > 1.f);
    movement.stop();
    assert(!testSlot.enabled && testSlot.rate == 1.f);
    testSlot = {1.1f, 1};
    walk(1600);
    movement.stop();
    assert(testSlot.enabled && testSlot.rate == 1.1f);
    testSlot = {1.f, 1};
    walk(1900);
    assert(testSlot.enabled && testSlot.rate > 1.f && !movement.needsSupport());
    movement.stop();
    assert(testSlot.enabled && testSlot.rate == 1.f);

    // Reproduce a missing slot. Never leave the player at the 5% rate.
    power.toggle();
    location = {};
    power.onFoot(user, 2000);
    location.x = .008f;
    power.onFoot(user, 2100);
    assert(power.enabled() && effective == assisted && rate * effective == 1.f);
    velocity.x = 1.6f;
    power.onFoot(user, 2200);
    for (int i = 1; i < 30; ++i) {
        location.x += .1f * effective * (1.6f + .8f * assistValue);
        power.onFoot(user, 2200 + 100ull*i);
        power.update();
    }
    assert(pushes > 0 && std::abs(effective * (1.6f + .8f*assistValue) - 1.6f) < .05f);
    const int moving = pushes;
    velocity.x = 0.f;
    power.onFoot(user, 5300);
    onFoot = false;
    power.onFoot(user, 5400);
    assert(moving == pushes);
    power.stop();
    restored(power);
    std::puts("Local movement, neutral and busy overrides, 20% assisted fallback, stopping and F2 cleanup passed.");
}
