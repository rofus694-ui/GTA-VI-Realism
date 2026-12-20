#pragma once
#include "rules.hpp"
#include <windows.h>
#include <cstring>

// Identification layout for 1.0.2.1, from Gamen0ut and Kerosene (MIT).
// Only a matching 64-bit model in a live record can be removed. The other
// identification fields, tier, stars and known vehicles are independent.
namespace realism {
namespace heat {
constexpr std::array<uint32_t, 6> tiers{
    0xDCE6E966, 0xB846A9F9, 0x79899614, 0x622EEB4E, 0x5D81EFFB, 0x9326A70C
};
struct Record {
    uint32_t count, marker;
    unsigned char description[0x68];
    uint64_t vehicle;
    unsigned char reserved[0x48];
    uint32_t capacity, used;
    uint64_t unknown;
    uint32_t tier, signature;
    bool valid() const {
        return signature == 0x6B1418B5 && marker == 1 && count && count <= 255 &&
               used && used <= capacity && capacity <= 255 &&
               std::find(tiers.begin(), tiers.end(), tier) != tiers.end();
    }
};
static_assert(offsetof(Record, vehicle) == 0x70 && sizeof(Record) == 0xD8);

inline bool forget(Record* r, uint64_t model) {
    __try {
        if (!model || r->vehicle != model || !r->valid()) return false;
        return static_cast<uint64_t>(InterlockedCompareExchange64(
            reinterpret_cast<volatile LONG64*>(&r->vehicle), 0, static_cast<LONG64>(model))) == model;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// Run a single time-sliced pass only after an interrupted vehicle call.
class Search {
    uintptr_t cursor = 0, regionEnd = 0;
    uint64_t model = 0;
    static constexpr uintptr_t limit = 0x200000000ull;
    static void chunk(uintptr_t begin, uintptr_t end, uint64_t key) {
        __try {
            for (auto addr = begin; addr < end; addr += 16) {
                auto* r = reinterpret_cast<Record*>(addr);
                if (r->signature == 0x6B1418B5 && r->vehicle == key) forget(r, key);
            }
        } __except(EXCEPTION_EXECUTE_HANDLER) {}
    }
public:
    void start(uint64_t key) { cursor = 0x10000; regionEnd = 0; model = key; }
    void cancel() { cursor = 0; }
    void tick() {
        if (!cursor) return;
        LARGE_INTEGER freq{}, startTime{}, now{};
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&startTime);
        do {
            if (cursor >= regionEnd) {
                MEMORY_BASIC_INFORMATION mi{};
                if (cursor >= limit || !VirtualQuery(reinterpret_cast<void*>(cursor), &mi, sizeof mi)) {
                    cancel();
                    break;
                }
                regionEnd = reinterpret_cast<uintptr_t>(mi.BaseAddress) + mi.RegionSize;
                if (regionEnd <= cursor) { cancel(); break; }
                if (mi.Type != MEM_PRIVATE || mi.State != MEM_COMMIT || mi.Protect != PAGE_READWRITE) {
                    cursor = regionEnd;
                }
            }
            if (cursor < regionEnd) {
                const auto end = std::min(cursor + 65536, regionEnd);
                chunk(cursor, std::min(end, regionEnd - sizeof(Record) + 1), model);
                cursor = end;
            }
            QueryPerformanceCounter(&now);
        } while (now.QuadPart - startTime.QuadPart < freq.QuadPart / 1250);
    }
};
}

struct VehicleReports {
    Reports calls;
    heat::Search search;
    uint64_t model = 0;
    std::vector<uint64_t> reported;

    bool known(uint64_t key) const {
        return std::find(reported.begin(), reported.end(), key) != reported.end();
    }
    void remember(uint64_t key) {
        if (key && !known(key)) reported.push_back(key);
    }
    void see(uint64_t key, Ped p, Time now, int delay) {
        if (!key || known(key)) return;
        if (key != model) {
            if (calls.pending()) remember(model);
            calls.clear();
            model = key;
        }
        search.cancel();
        calls.see(p, now, delay);
    }
    template<class Alive>
    void advance(Time now, Alive alive) {
        switch (calls.advance(now, alive)) {
            case Outcome::Reported: remember(model); break;
            case Outcome::Interrupted: search.start(model); break;
            default: break;
        }
        search.tick();
    }
};
}
