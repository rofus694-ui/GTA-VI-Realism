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
uint64_t command, args[2], result;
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
    UnmapViewOfFile(view);
    CloseHandle(mapping);
    CloseHandle(file);
    std::puts("Read-only verification of the game timer and both player native layouts passed.");
}
}

void nativeInit(uint64_t id) { command = id; count = 0; }
void nativePush64(uint64_t value) { assert(count < 2); args[count++] = value; }
void showNotification(const char*) {}
uint64_t* nativeCall() {
    ++calls;
    result = 0;
    switch (command) {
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
            assert(argument(1) == 1.f || effective == slow);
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
}
