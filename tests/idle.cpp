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

void nativeInit(uint64_t) { ++natives; }
void nativePush64(uint64_t) {}
uint64_t* nativeCall() {
    static uint64_t empty[16]{};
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
void showNotification(const char*) { assert(hotkeyOnly); }
void logLine(const char* line) {
    // The hotkey-only mock intentionally supplies no mapped game image.
    if (hotkeyOnly && std::strstr(line, "unsupported player movement layout")) return;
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
        s.witnesses = s.sounds = s.radio = s.cars = s.intervene = false;
        s.intimidation = s.injuries = s.superhero = false;
    }
    assert(!s.enabled());
    realism::run();
    assert(stops == 1 && !waits && !keys && !lookups && !natives);
    std::puts("All off: script exited with zero gameplay calls, key handlers, waits or heap searches.");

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
}
