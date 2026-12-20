#pragma once
#include "types.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace realism {
using Time = uint64_t;

struct Settings {
    bool witnesses = true;
    bool radio = true;
    bool cars = true;
    bool sounds = true;
    bool intervene = false;
    bool intimidation = true;
    bool injuries = true;
    bool movement = true;
    bool arms = true;
    bool pain = true;
    bool shotgun = true;
    bool neck = true;
    bool superhero = true;
    int heroKey = 0x71; // F2
    int delay = 5;
    int hearing = 65;
    int distanceCm = 100;
    int alone = 10;
    int group = 50;
    int fatality = 70;
    int unconscious = 30;

    bool lawEnabled() const { return witnesses || radio || cars || sounds || intervene; }
    bool usesActors() const { return lawEnabled() || intimidation || injuries; }
    bool enabled() const { return usesActors() || superhero; }
};

// A pending report belongs to one observer. Losing sight doesn't stop a call.
enum class Outcome { Waiting, Interrupted, Reported };
class Reports {
    struct Call { Ped observer; Time due; };
    std::vector<Call> calls;
public:
    bool pending() const { return !calls.empty(); }
    void clear() { calls.clear(); }
    void see(Ped p, Time now, int seconds) {
        for (auto& call : calls) if (call.observer == p) return;
        calls.push_back({p, now + 1000ull * seconds});
    }
    template<class CanReport>
    Outcome advance(Time now, CanReport canReport) {
        if (calls.empty()) return Outcome::Waiting;
        std::erase_if(calls, [&](const Call& call) { return !canReport(call.observer); });
        if (calls.empty()) return Outcome::Interrupted;
        if (std::any_of(calls.begin(), calls.end(), [now](const Call& call) { return now >= call.due; })) {
            clear();
            return Outcome::Reported;
        }
        return Outcome::Waiting;
    }
};

inline bool resists(const Settings& s, bool armed, int people, int roll) {
    return armed && roll < (people >= 4 ? s.group : s.alone);
}

enum class Hit { Other, Head, Neck, LeftLeg, RightLeg, Arm };
constexpr Hash tag(const char* name) {
    Hash h = 0;
    for (; *name; ++name) {
        h += static_cast<unsigned char>(*name);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

inline Hit classify(Hash bone) {
    switch (bone) {
        case tag("skel_neck"): case tag("skel_neck_1"):
        case tag("skel_neck0"): case tag("skel_neck1"): case tag("skel_neck2"): return Hit::Neck;
        case tag("skel_head"): case tag("fb_jaw"): case tag("fb_l_eyeball"):
        case tag("fb_r_eyeball"): return Hit::Head;
        case tag("skel_l_thigh"): case tag("skel_l_calf"): case tag("skel_l_foot"):
        case tag("skel_l_toe0"): return Hit::LeftLeg;
        case tag("skel_r_thigh"): case tag("skel_r_calf"): case tag("skel_r_foot"):
        case tag("skel_r_toe0"): return Hit::RightLeg;
        case tag("skel_l_clavicle"): case tag("skel_r_clavicle"):
        case tag("skel_l_upperarm"): case tag("skel_l_forearm"): case tag("skel_l_hand"):
        case tag("skel_r_upperarm"): case tag("skel_r_forearm"): case tag("skel_r_hand"):
            return Hit::Arm;
        default: return Hit::Other;
    }
}

// 1.0.2.1 limb slots, ordered from the extremities toward the torso.
constexpr uint64_t limbMask(Hash bone) {
    constexpr Hash parts[] = {
        tag("skel_l_hand"), tag("skel_l_forearm"), tag("skel_l_upperarm"),
        tag("skel_r_hand"), tag("skel_r_forearm"), tag("skel_r_upperarm"),
        tag("skel_l_foot"), tag("skel_l_calf"), tag("skel_l_thigh"),
        tag("skel_r_foot"), tag("skel_r_calf"), tag("skel_r_thigh")
    };
    if (bone == tag("skel_l_toe0")) bone = tag("skel_l_foot");
    if (bone == tag("skel_r_toe0")) bone = tag("skel_r_foot");
    if (bone == tag("skel_l_clavicle")) bone = tag("skel_l_upperarm");
    if (bone == tag("skel_r_clavicle")) bone = tag("skel_r_upperarm");
    for (size_t i = 0; i < std::size(parts); ++i)
        if (parts[i] == bone) return 1ull << (i + 3);
    return 0;
}

constexpr bool allowedKey(int key) {
    return (key >= 0x71 && key <= 0x7B) ||
           (key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9');
}

struct Injury {
    bool left = false, right = false, arm = false;
    Time wake = 0, bleedUntil = 0;
    int bleedStartHealth = 0;
    bool hurt() const { return arm || left || right || wake || bleedUntil; }
    bool canCall(const Settings& s) const { return !bleedUntil && !wake && !(arm && s.arms); }
    void startBleeding(Time now, int hp) {
        if (bleedUntil) return;
        wake = 0;
        bleedUntil = now + 10000;
        bleedStartHealth = std::max(1, hp);
    }
    int remainingHealth(Time now, int hp) const {
        if (!bleedUntil || hp <= 0) return hp;
        if (now >= bleedUntil) return 0;
        const auto limit = (bleedStartHealth * (bleedUntil - now) + 9999) / 10000;
        return std::min(hp, static_cast<int>(limit));
    }
    int legs() const { return int(left) + int(right); }

    void mark(Hit hit, bool critical, Time now, int seconds) {
        left |= hit == Hit::LeftLeg;
        right |= hit == Hit::RightLeg;
        arm |= hit == Hit::Arm;
        if (critical || hit == Hit::Head) wake = now + 1000ull * seconds;
    }
    bool awaken(Time now) {
        if (!wake || now < wake) return false;
        wake = 0;
        return true;
    }
};
}
