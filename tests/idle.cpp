// Run the actual plugin entry loop against a strict, in-process SDK mock.
#include "../src/plugin.cpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>

namespace {
int lookups = 0, waits = 0, stops = 0, keys = 0;
int natives = 0;
bool hotkeyOnly = false;
void* host = nullptr;
void WINAPI runScript(void*) { realism::run(); std::abort(); }
alignas(8) uintptr_t program[8]{}, runner[8]{}, context[8]{}, provider[8]{}, ctl[8]{};
constexpr uintptr_t types = 0x10000000;
uintptr_t addr(void* p) { return reinterpret_cast<uintptr_t>(p); }
}

namespace {
uint64_t current = 0, args[20]{};
int arg = 0, hp = 90;
bool damageable = true, targeting = true;
bool firing = false, gettingUp = false;
int falls = 0;
bool sawPhysics = false, sawPlayback = false;
uint32_t bone = realism::tag("skel_neck0");
constexpr Ped user{101,101}, victim{202,202};
}
void nativeInit(uint64_t id) { ++natives; current = id; arg = 0; }
void nativePush64(uint64_t v) { args[arg++] = v; }
uint64_t* nativeCall() {
    static uint64_t empty[16]{};
    std::fill(std::begin(empty), std::end(empty), 0);
    switch (current) {
        case 0xD225B15A307E896Eull: case 0x566D8862467FF9E2ull:
        case 0xD1F0E9882BD42914ull: empty[0] = 1; break;
        case 0x158C3F087DC97878ull: empty[0] = hp; break;
        case 0x18AFB44582A4E077ull: empty[0] = hp == 0; break;
        case 0x147B8D736C3749B2ull: empty[0] = user.a; empty[1] = user.b; break;
        case 0x4D2D23A6E9001BD5ull: empty[0] = 0x63701876; break;
        case 0xA30CCB4C6C838EE9ull: empty[0] = 1; break;
        case 0x42615B6328A69F09ull:
            *reinterpret_cast<uint64_t*>(args[2]) = bone;
            empty[0] = 1;
            break;
        case 0x32F80E5ECB9E97D7ull: empty[0] = firing; break;
        case 0xEEBC537984918413ull: empty[0] = 1; break;
        case 0x4C80A64DFE011982ull: empty[0] = 1; break;
        case 0x0D0FF113D58B1E2Aull: empty[0] = gettingUp; break;
        case 0x54B629567F80CD9Aull: ++falls; empty[0] = 1; break;
        case 0x742054EA53D89812ull: hp = static_cast<int>(args[2]); break;
        case 0x0D0FFA028A20618Cull: empty[0] = damageable; break;
        case 0x46F179E0F2F92ADDull: damageable = args[2] != 0; break;
        case 0xF47CF152597E83EEull:
            if (targeting) {
                *reinterpret_cast<Entity*>(args[1]) = victim;
                empty[0] = 1;
            }
            break;
    }
    return empty;
}
BOOL nativeExists(uint64_t) { assert(hotkeyOnly); return TRUE; }
uint32_t getGameVersion() { assert(hotkeyOnly); return 1794606036; }
void* getGameBase() { assert(hotkeyOnly); return nullptr; }
void scriptRegister(HMODULE, void (*)()) {}
void scriptUnregister(HMODULE) {}
void unloadHandlerRegister(HMODULE, void (*)()) {}
void keyboardHandlerRegister(KeyboardHandler) { assert(hotkeyOnly); }
void keyboardHandlerUnregister(KeyboardHandler) {}
void drawText(const char* line, float, float, float, uint32_t, int) {
    ++natives;
    sawPhysics |= std::strstr(line, "Ground physics") != nullptr;
    sawPlayback |= std::strstr(line, "Backward crawl   /   playing") != nullptr;
}
void drawRect(float, float, float, float, uint32_t) { ++natives; }
void showNotification(const char*) { assert(hotkeyOnly); }
void logLine(const char* line) {
    // The hotkey-only mock intentionally supplies no mapped game image.
    if (hotkeyOnly && std::strstr(line, "unsupported player movement layout")) return;
    if (hotkeyOnly && (std::strstr(line,"both leg sides") || std::strstr(line,"crawl") ||
                        std::strstr(line,"neck reaction") || std::strstr(line,"neck clips") ||
                        std::strstr(line,"get-up attempt"))) return;
    assert(std::strstr(line, "all features off"));
    ++stops;
}
void blockGameKey(int key) { assert(hotkeyOnly && key == VK_F2); ++keys; }
void scriptWait(DWORD) { assert(hotkeyOnly); ++waits; SwitchToFiber(host); }
int flowRun(const char* line, char* out, int cap) {
    assert(!std::strcmp(line, "ctl"));
    ++lookups;
    std::snprintf(out, cap,
        "program 0x%llX  runner type rec 0x01\nrunner 0x%llX  state 0x%llX  active nodes 1"
        "\ncontroller 0x%llX  busy 0  +57 0  +58 0  IsRunning true  api 0x08",
        addr(program), addr(runner), addr(context), addr(ctl));
    return 1;
}

int wmain(int argc, wchar_t** argv) {
    auto& s = realism::settings;
    if (argc > 1) {
        realism::readSettings(argv[1]);
    } else {
        // Child settings can remain checked under a disabled parent.
        s.defense = s.interviews = s.witnesses = s.sounds = s.radio = s.cars = s.intervene = false;
        s.intimidation = s.injuries = s.superhero = false;
    }
    assert(!s.enabled());
    realism::run();
    assert(stops == 1 && !waits && !keys && !lookups && !natives);
    std::puts("All off: script exited with zero gameplay calls, key handlers, waits or heap searches.");

    realism::RecoveryClock timing;
    timing.advance(1000, true);
    for (int frame = 1; frame <= 100; ++frame) timing.advance(1000 + frame * 100ull, true);
    assert(timing.elapsed == 10001);
    realism::RecoveryClock fastFrames;
    fastFrames.advance(1000, true);
    for (int j = 1; j <= 1000; ++j) fastFrames.advance(1000 + j * 10ull, j % 2 == 0);
    assert(fastFrames.elapsed == 10001);
    assert(timing.advance(11100, false) == 10001);
    assert(timing.advance(21100, true) == 10001);
    s.superhero = hotkeyOnly = true;
    s.heroKey = VK_F2;
    host = ConvertThreadToFiber(nullptr);
    auto* fiber = CreateFiber(0, runScript, nullptr);
    assert(host && fiber);
    for (int i = 0; i < 10000; ++i) SwitchToFiber(fiber);
    DeleteFiber(fiber);
    ConvertFiberToThread();
    assert(waits == 10000 && keys == 10000 && !lookups && !natives);
    std::puts("Hotkey only: 10000 idle ticks without game natives, crowd or mission scans.");

    program[2] = 0x08d17348;
    program[6] = types;
    ctl[0] = types + 17881 * 0x88;
    ctl[2] = addr(runner);
    runner[0] = types + 15749 * 0x88;
    runner[1] = addr(context);
    runner[4] = 1;
    context[0] = types + 19552 * 0x88;
    context[2] = addr(provider);
    provider[0] = types + 14843 * 0x88;
    realism::StoryGate story;
    for (int i = 0; i < 10000; ++i) assert(story.freeRoam(i * 35ull));
    runner[4] = 0;
    assert(!story.freeRoam(350000));
    runner[4] = 1;
    ctl[7] = 1;
    assert(!story.freeRoam(350100));
    ctl[7] = 0;
    assert(story.freeRoam(350200) && lookups == 1);
    ctl[2] = 0;
    assert(!story.freeRoam(350300));
    for (int i = 1; i < 100; ++i) assert(!story.freeRoam(350300 + i * 95ull));
    assert(lookups == 2);
    ctl[2] = addr(runner);
    assert(story.freeRoam(361000) && lookups == 3);
    std::puts("Story guard: one lookup for 10000 stable frames, mission pause, invalidation and recovery passed.");

    // The engine dropped the target and shooting flag between two frames.
    // A fatal hit must reach the reaction before the normal 130 ms sampler.
    s.superhero = s.pain = s.shotgun = false;
    s.injuries = s.neck = true;
    auto& tracked = realism::actors[victim];
    tracked.health = hp;
    tracked.lastSeen = 1000;
    realism::update(user, 1000, 1000, 1000);
    assert(tracked.priorityUntil == 1400 && tracked.nextHealthCheck == 1130);
    targeting = false;
    hp = 0;
    realism::update(user, 1033, 1033, 1033);
    assert(hp > 0 && damageable && tracked.injury.bleedUntil == 6033);
    realism::update(user, 6032, 6032, 6032);
    assert(hp > 0 && damageable);
    realism::update(user, 6033, 6033, 6033);
    assert(!hp && damageable);
    std::puts("Dropped aim target: fatal damage caught on the next frame and released at 5000 game ms.");

    realism::actors.clear();
    auto& survivor = realism::actors[victim];
    survivor.health = 100;
    survivor.lastSeen = 7000;
    s.blackout = 0;
    s.movement = true;
    targeting = firing = true;
    bone = realism::tag("skel_r_calf");
    hp = 52;
    realism::update(user, 7000, 7000, 7000);
    assert(survivor.injury.right && survivor.injury.willCollapse);
    firing = false;
    realism::update(user, 12000, 12000, 12000);
    assert(survivor.injury.wake == 22000 && survivor.sleeping && survivor.injury.legs() == 1);
    // Another actual shot registered on the other foot, with no HP change.
    bone = realism::tag("skel_l_foot");
    firing = true;
    realism::update(user, 12300, 12300, 12300);
    assert(survivor.injury.grounded(s) && survivor.injury.hits == 2);
    // No target or nearby list entries while the actor tries to get back up.
    targeting = firing = false;
    realism::update(user, 14800, 14800, 14800);
    realism::update(user, 21999, 12499, 21999);
    assert(survivor.sleeping && survivor.injury.wake == 22000);
    gettingUp = true;
    realism::update(user, 22000, 12500, 22000);
    assert(!survivor.sleeping && survivor.recovered && damageable && hp == 52);
    assert(falls == 2 && survivor.floor && survivor.injury.hits == 2 && !survivor.sleeping);
    realism::update(user, 22090, 12504, 22090);
    assert(falls == 2);
    std::puts("Opposite foot without HP loss, same blackout, missing nearby snapshot and late get-up passed.");
    realism::onKey(VK_F6, 0, 0, FALSE, FALSE, FALSE, FALSE);
    assert(realism::injuryPanel);
    realism::drawInjuries({}, 22090, 22090);
    assert(sawPhysics && !sawPlayback);
    survivor.motion.dict = realism::ground::backward[0].dict;
    realism::drawInjuries(victim, 28400, 28400);
    assert(!sawPlayback);
    survivor.motion.confirmed = true;
    realism::drawInjuries(victim, 28500, 28500);
    assert(sawPlayback);
    realism::onKey(VK_F6, 0, 0, FALSE, FALSE, FALSE, FALSE);
    assert(!realism::injuryPanel);
    std::puts("F6 follows a downed actor outside the nearby list and distinguishes confirmed playback.");

    // A hit on the first frame of targeting may precede the HP baseline.
    realism::Actor firstFrame;
    bone = realism::tag("skel_r_foot");
    assert(!realism::extraRegion(user, victim, firstFrame, false, true));
    assert(!realism::extraRegion(user, victim, firstFrame, true, false));
    assert(realism::extraRegion(user, victim, firstFrame, true, true) == bone);
    firstFrame.lastBone = bone;
    assert(!realism::extraRegion(user, victim, firstFrame, true, true));
    firstFrame.lastBone = 0;
    bone = realism::tag("skel_neck0");
    assert(realism::extraRegion(user, victim, firstFrame, true, true) == bone);

    // Check an NPC removed from the live list by the engine, then
    // observed alive again on the same handle. No second health drop.
    s.shotgun = true;
    survivor.motion = {};
    hp = 0;
    bone = 0;
    gettingUp = false;
    realism::update(user, 30200, 30200, 30200);
    assert(survivor.corpse);
    hp = 40;
    gettingUp = true;
    realism::update(user, 30800, 30800, 30800);
    assert(!survivor.corpse && survivor.injury.grounded(s) && falls == 3);
    std::puts("First-frame targeting, stale hits and restored two-foot state passed.");
}
