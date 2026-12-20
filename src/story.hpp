#pragma once
#include "main.h"
#include "rules.hpp"
#include <cstdlib>
#include <cstring>

namespace realism {
// ViceHook 0.10.1's getFlowState scans both script heaps on every call.
// Resolve once through the SDK's read-only "flow ctl" query. Check the
// controller, runner and context on the game thread before using the two
// flags. Object layouts follow ViceHook src/flow.cpp on Xbox 1.0.2.1.
class StoryGate {
    uintptr_t program = 0, runner = 0, controller = 0;
    Time retryAfter = 0;
    bool running = false;
    enum class State { Missing, Paused, Roaming };

    static uintptr_t address(const char* report, const char* field) {
        const auto* p = std::strstr(report, field);
        if (!p) return 0;
        p += std::strlen(field);
        if (p[0] != '0' || p[1] != 'x') return 0;
        char* end = nullptr;
        const auto value = std::strtoull(p, &end, 16);
        return *end == ' ' && value >= 0x10000 && value < 0x800000000000ull && !(value & 7) ? value : 0;
    }
    template<typename T>
    static T read(uintptr_t pointer) { return *reinterpret_cast<const volatile T*>(pointer); }
    static bool matches(uintptr_t obj, uintptr_t types, uintptr_t index) {
        return obj && (read<uintptr_t>(obj) & 0x00ffffffffffffffull) == types + index * 0x88;
    }
    State check() const {
        if (!controller || !runner || !program) return State::Missing;
        __try {
            if (read<uint32_t>(program + 0x10) != 0x08d17348) return State::Missing;
            const auto types = read<uintptr_t>(program + 0x30);
            if (!types || !matches(controller, types, 17881) ||
                read<uintptr_t>(controller + 16) != runner || !matches(runner, types, 15749))
                return State::Missing;
            const auto context = read<uintptr_t>(runner + 8);
            if (!matches(context, types, 19552) || !matches(read<uintptr_t>(context + 16), types, 14843))
                return State::Missing;
            if (read<unsigned char>(controller + 56) != 0 || read<unsigned char>(runner + 32) != 1)
                return State::Paused;
            return running ? State::Roaming : State::Missing;
        } __except(EXCEPTION_EXECUTE_HANDLER) { return State::Missing; }
    }

public:
    bool freeRoam(Time sample) {
        const auto state = check();
        if (state != State::Missing) return state == State::Roaming;
        controller = 0;
        if (sample < retryAfter) return false;
        retryAfter = sample + 10000;
        char report[2048]{};
        if (!flowRun("ctl", report, static_cast<int>(sizeof report))) return false;
        program = address(report, "program ");
        runner = address(report, "\nrunner ");
        controller = address(report, "\ncontroller ");
        running = std::strstr(report, "  IsRunning true  ") != nullptr;
        return check() == State::Roaming;
    }
};
}
