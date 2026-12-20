#pragma once
#include "main.h"
#include <cstring>

// Xbox Series 1.0.2.1 only. Engine interface documented by bbc-mods and
// OverkillVI. Use the same entity resolver as Simple Menu. No code patches.
namespace realism::limbs {
inline uintptr_t image = 0;
constexpr uintptr_t resolve = 0x0526E340;
constexpr uintptr_t initialize = 0x01BFC6F0;
constexpr uintptr_t process = 0x033A8E00;
constexpr uint32_t none = 0x1FFFF;

inline bool connect(uintptr_t base) {
    image = 0;
    if (!base) return false;
    __try {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 64 || dos->e_lfanew > 4096) return false;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != 1794606036 ||
            nt->OptionalHeader.SizeOfImage != 0x0B06D000) return false;
        const auto* bytes = reinterpret_cast<const unsigned char*>(base);
        if (memcmp(bytes + resolve, "\x56\x48\x83\xec\x20\xe8\x86\x8f\x1c\xfb\x48\x85", 12) ||
            memcmp(bytes + initialize, "\x56\x48\x83\xec\x20\xc4\xe2\x79\x18\x05\xe2\xd8", 12) ||
            memcmp(bytes + process, "\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81", 14) ||
            memcmp(bytes + process + 0xdd, "\x80\x7d\x6e\x00\x75\x51", 6)) return false;
        image = base;
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

struct PedPool {
    uintptr_t first;
    uint32_t stride, count;
    unsigned char reserved[24];
    const uint32_t* generations;
    uint32_t allocated;

    uint32_t id(Ped p) const {
        if (!first || !generations || !allocated || !stride || stride > 65536 || count > 131072) return none;
        alignas(16) Ped ref = p;
        auto lookup = reinterpret_cast<uintptr_t (*)(const Ped*)>(image + resolve);
        const auto address = lookup(&ref);
        if (address < first || (address - first) % stride != 0) return none;
        const auto slot = (address - first) / stride;
        if (slot >= count) return none;
        const auto entry = generations[slot];
        if ((entry & allocated) != allocated) return none;
        return static_cast<uint32_t>(slot) | (entry & 0x07fe0000);
    }
};
static_assert(offsetof(PedPool, generations) == 0x28);

inline bool apply(Ped ped, Ped player, uint64_t bit) {
    if (!image || ped == player || !(bit & 0x7ff8) || (bit & (bit - 1))) return false;
    __try {
        auto* pool = *reinterpret_cast<PedPool**>(image + 0x0ABB6918);
        const auto manager = *reinterpret_cast<uintptr_t*>(image + 0x0AB56D88);
        if (!pool || !manager) return false;
        const uint32_t victim = pool->id(ped);
        const uint32_t attacker = pool->id(player);
        if (victim == none || attacker == none || victim == attacker) return false;
        alignas(16) unsigned char event[128]{};
        reinterpret_cast<void (*)(void*)>(image + initialize)(event);
        memcpy(event, &victim, sizeof victim);
        memcpy(event + 4, &attacker, sizeof attacker);
        memcpy(event + 8, &none, sizeof none);
        memcpy(event + 0x60, &bit, sizeof bit);
        event[0x6c] = 1;
        event[0x6d] = 0;
        event[0x6e] = 1;
        return reinterpret_cast<unsigned char (*)(uintptr_t, void*)>(image + process)(manager, event) != 0;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        image = 0;
        return false;
    }
}
}
