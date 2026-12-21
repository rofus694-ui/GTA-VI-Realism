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
    bool defense = true;
    bool cars = true;
    bool sounds = true;
    bool intervene = false;
    bool interviews = true;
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
    int blackout = 35;
    int statusKey() const { return superhero && heroKey == 0x75 ? 0x76 : 0x75; } // F6, F7 if taken

    bool lawEnabled() const { return defense || witnesses || radio || cars || sounds || intervene || interviews; }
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

enum class Hit { Other, Head, Neck, LeftLeg, RightLeg, LeftArm, RightArm };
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
        case tag("skel_neck_0"): case tag("skel_neck_2"):
        case tag("skel_neck0"): case tag("skel_neck1"): case tag("skel_neck2"): return Hit::Neck;
        case tag("skel_head"): case tag("fb_jaw"): case tag("fb_l_eyeball"):
        case tag("fb_r_eyeball"): return Hit::Head;
        case tag("skel_l_ankle"): case tag("skel_l_toe"): case tag("skel_l_knee"):
        case tag("mh_l_knee"): case tag("ik_l_foot"): case tag("skel_l_toe1"):
        case tag("skel_l_thigh"): case tag("skel_l_calf"): case tag("skel_l_foot"):
        case tag("skel_l_toe0"): case tag("rb_l_thighroll"): case tag("rb_l_calfroll"): return Hit::LeftLeg;
        case tag("skel_r_ankle"): case tag("skel_r_toe"): case tag("skel_r_knee"):
        case tag("mh_r_knee"): case tag("ik_r_foot"): case tag("skel_r_toe1"):
        case tag("skel_r_thigh"): case tag("skel_r_calf"): case tag("skel_r_foot"):
        case tag("skel_r_toe0"): case tag("rb_r_thighroll"): case tag("rb_r_calfroll"): return Hit::RightLeg;
        case tag("skel_l_elbow"): case tag("mh_l_elbow"): case tag("skel_l_wrist"):
        case tag("skel_l_clavicle"): case tag("skel_l_hand"): case tag("skel_l_forearm"):
        case tag("skel_l_upperarm"): case tag("rb_l_armroll"): case tag("rb_l_forearmroll"):
        case tag("skel_l_finger00"): case tag("skel_l_finger01"): case tag("skel_l_finger02"):
        case tag("skel_l_finger10"): case tag("skel_l_finger11"): case tag("skel_l_finger12"):
        case tag("skel_l_finger20"): case tag("skel_l_finger21"): case tag("skel_l_finger22"):
        case tag("skel_l_finger30"): case tag("skel_l_finger31"): case tag("skel_l_finger32"):
        case tag("skel_l_finger40"): case tag("skel_l_finger41"): case tag("skel_l_finger42"):
            return Hit::LeftArm;
        case tag("skel_r_elbow"): case tag("mh_r_elbow"): case tag("skel_r_wrist"):
        case tag("skel_r_clavicle"): case tag("skel_r_hand"): case tag("skel_r_forearm"):
        case tag("skel_r_upperarm"): case tag("rb_r_armroll"): case tag("rb_r_forearmroll"):
        case tag("skel_r_finger00"): case tag("skel_r_finger01"): case tag("skel_r_finger02"):
        case tag("skel_r_finger10"): case tag("skel_r_finger11"): case tag("skel_r_finger12"):
        case tag("skel_r_finger20"): case tag("skel_r_finger21"): case tag("skel_r_finger22"):
        case tag("skel_r_finger30"): case tag("skel_r_finger31"): case tag("skel_r_finger32"):
        case tag("skel_r_finger40"): case tag("skel_r_finger41"): case tag("skel_r_finger42"):
            return Hit::RightArm;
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
    bool left = false, right = false, leftArm = false, rightArm = false;
    bool leftElbow = false, rightElbow = false;
    static constexpr Time sleepMs = 10000;
    bool neck = false, firstCriticalSeen = false, willCollapse = false;
    unsigned hits = 0;
    Time panicUntil = 0, downUntil = 0, wake = 0, bleedUntil = 0;
    int bleedStartHealth = 0;
    void noteArm(Hit hit, Hash part) {
        const bool elbow = part == tag("skel_l_forearm") || part == tag("skel_r_forearm") ||
            part == tag("skel_l_upperarm") || part == tag("skel_r_upperarm") ||
            part == tag("skel_l_clavicle") || part == tag("skel_r_clavicle") ||
            part == tag("rb_l_armroll") || part == tag("rb_r_armroll") ||
            part == tag("rb_l_forearmroll") || part == tag("rb_r_forearmroll") ||
            part == tag("skel_l_elbow") || part == tag("skel_r_elbow") ||
            part == tag("mh_l_elbow") || part == tag("mh_r_elbow");
        leftElbow |= elbow && hit == Hit::LeftArm;
        rightElbow |= elbow && hit == Hit::RightArm;
    }
    bool arms() const { return leftArm || rightArm; }
    int legs() const { return int(left) + int(right); }
    bool hurt() const { return hits || neck; }
    bool occupied() const { return wake || panicUntil || downUntil || neck; }
    bool grounded(const Settings& s) const { return s.movement && left && right; }
    bool canFight(const Settings& s) const { return !grounded(s) && !occupied() && !(arms() && s.arms); }
    bool canCall(const Settings& s) const { return !occupied() && !(arms() && s.arms); }
    bool due(Time now) const {
        return (panicUntil && now >= panicUntil) || (downUntil && now >= downUntil) ||
               (wake && now >= wake) || (bleedUntil && now >= bleedUntil);
    }
    void startNeck(Time now) {
        if (neck) return;
        neck = true;
        wake = panicUntil = downUntil = 0;
        bleedUntil = now + 5000;
    }
    int remainingHealth(Time now, int hp) const {
        if (!bleedUntil || hp <= 0) return hp;
        if (now >= bleedUntil) return 0;
        if (neck) return hp;
        const auto limit = (bleedStartHealth * (bleedUntil - now) + 11999) / 12000;
        return std::min(hp, static_cast<int>(limit));
    }
    float rate() const {
        if (legs() == 1) return 0.55f;
        return std::max(0.35f, 0.95f - 0.13f * hits);
    }
    float limp() const {
        if (legs() == 1) return 0.6f;
        return std::min(1.f, 0.19f + 0.16f * hits);
    }
    void mark(Hit hit, bool critical, Time now, int hp, int chance,
              int blackoutRoll, int firstChance) {
        if (neck) return;
        left |= hit == Hit::LeftLeg;
        right |= hit == Hit::RightLeg;
        leftArm |= hit == Hit::LeftArm;
        rightArm |= hit == Hit::RightArm;
        ++hits;
        if (hits >= 4 && !bleedUntil && chance < 35) {
            bleedUntil = now + 12000;
            bleedStartHealth = std::max(1, hp);
        }
        // A second impact still records its side, but cannot extend sleep.
        if (wake) return;
        const bool limbCollapse = hit == Hit::LeftLeg || hit == Hit::RightLeg ||
            ((hit == Hit::LeftArm || hit == Hit::RightArm) && leftArm && rightArm);
        if (panicUntil) {
            willCollapse |= limbCollapse;
            return;
        }
        if (hit == Hit::Head) {
            downUntil = 0;
            wake = now + sleepMs;
        } else if (critical || limbCollapse) {
            downUntil = 0;
            willCollapse = limbCollapse || firstCriticalSeen || blackoutRoll < firstChance;
            firstCriticalSeen = true;
            panicUntil = now + 5000;
        } else {
            downUntil = now + 2500;
        }
    }
    bool collapse(Time now) {
        if (!panicUntil || now < panicUntil) return false;
        if (willCollapse) wake = now + sleepMs;
        panicUntil = 0;
        willCollapse = false;
        return wake != 0;
    }
    bool awaken(Time now) {
        if (!wake || now < wake) return false;
        wake = 0;
        return true;
    }
};
}
