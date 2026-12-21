// Included by scene.hpp inside namespace realism.
// 1.0.2.1 task layouts from the VISE ped task notes (links in README).
namespace ground {
// Pairs from the VI clip catalogue. Request only names known to this
// build and use the exact same pair to check playback and to release it.
struct Pair { Hash dict, clip; };
constexpr Pair backward[]{
    {tag("gameplay@locomotion@male_generic@downed@incap@left_leg@reposition@v03"), tag("moving_bwd_180_v01")},
    {tag("gameplay@locomotion@male_generic@downed@incap@right_leg@reposition@v03"), tag("moving_bwd_180_v01")},
    {tag("gameplay@locomotion@male_generic@downed@incap@left_leg@reposition@v01"), tag("moving_bwd_180_v01")}
};
constexpr Pair standing[]{
    {tag("gameplay@locomotion@male_generic@injured@mortally@neck@standing@idle@stance_left"), tag("idle")},
    {tag("gameplay@locomotion@male_generic@injured@mortally@neck@standing"), tag("idle")}
};
constexpr Pair lying[]{
    {tag("gameplay@locomotion@male_generic@injured@mortally@neck@ground@idle@stance_left"), tag("idle")},
    {tag("gameplay@locomotion@male_generic@injured@mortally@neck@ground@idle@stance_right"), tag("idle")},
    {tag("gameplay@locomotion@male_generic@injured@mortally@neck@ground"), tag("idle")}
};
static_assert(backward[0].dict == 0x729F4FE4u && backward[0].clip == 0x4AA8D50Fu &&
              standing[0].dict == 0x4EC080ABu && lying[0].dict == 0x6C5809B0u);
constexpr uint64_t play = 0xB818030E885E113Aull;
constexpr uint64_t fall = 0x54B629567F80CD9Aull;


struct alignas(16) Animation {
    uint64_t reserved = 0;
    Hash dict = 0, clip = 0;
    float phase = 0.f, speed = 1.f, weight = 1.f;
    Hash filter = 0;
    float blendIn = .28f, blendOut = .24f;
    int duration = -1;
    uint32_t normalTime[3]{};
    uint64_t flags = 1, secondary = 0, ik = 0;
    float overrideIn = -1.f;
    uint32_t unused[15]{};
};
static_assert(sizeof(Animation) == 0x90 && offsetof(Animation, flags) == 0x38 &&
              offsetof(Animation, overrideIn) == 0x50);

struct alignas(16) Relax {
    uint32_t kind = 0x4349E22Bu;
    int minMs = 2200, maxMs = 2800;
    uint32_t padding[61]{};
};
static_assert(sizeof(Relax) == 256);

enum class Stream { Missing, Loading, Ready };
struct Request { Stream state = Stream::Missing; Time until = 0; };
inline std::map<Hash,Request> requests;
inline void reset() {
    for (const auto& [id, r] : requests)
        if (r.until) STREAMING::REMOVE_ANIM_DICT(static_cast<int>(id));
    requests.clear();
}
// There are at most eight entries shared by all nearby actors. Never
// wait for streaming on the script thread or repeatedly request a miss.
inline Stream stream(Hash hash, Time now) {
    auto [it, first] = requests.try_emplace(hash);
    auto& r = it->second;
    const auto id = static_cast<int>(hash);
    if (first) {
        if (!nativeExists(play) || !nativeExists(0x593B6EB7211B62A3ull) ||
            !nativeExists(0xF280EAF2AC80BB34ull) || !nativeExists(0xFF64BF35D8009017ull) ||
            !nativeExists(0xCDE06B4B579D5D52ull) || !nativeExists(0xAC5CC2B9B89CEBAFull) ||
            !STREAMING::DOES_ANIM_DICT_EXIST(id)) return Stream::Missing;
        STREAMING::REQUEST_ANIM_DICT(id);
        r.state = Stream::Loading;
        r.until = now + 5000;
    }
    if (r.state == Stream::Loading || (r.state == Stream::Missing && r.until && now >= r.until)) {
        if (STREAMING::HAS_ANIM_DICT_LOADED(id)) r.state = Stream::Ready;
        else if (now >= r.until) {
            r.state = Stream::Missing;
            r.until = now + 2500;
        }
    }
    return r.state;
}

// Return -1 for no usable skeleton, 0 for ground level, 1 for standing.
inline int posture(Ped p, Actor& a) {
    if (a.headIndex == -2) {
        a.headIndex = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(tag("skel_head")));
        a.footIndex = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(tag("skel_l_foot")));
        if (a.footIndex <= 0) a.footIndex = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(tag("skel_r_foot")));
    }
    if (a.headIndex <= 0 || a.footIndex <= 0) return -1;
    const auto top = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, a.headIndex);
    const auto bottom = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, a.footIndex);
    const auto gap = distance2(top, bottom);
    if (!(gap > .16f && gap < 5.76f)) return -1;
    return top.z - bottom.z > 1.16f ? 1 : 0;
}
inline bool upright(Ped p, Actor& a) {
    return TASK::IS_PED_GETTING_UP(p) || TASK::IS_PED_WALKING(p) ||
           TASK::IS_PED_RUNNING(p) || TASK::IS_PED_SPRINTING(p) || posture(p, a) == 1;
}

// A play request has no return value. Verify it after blending, also
// checking for the case where the get-up task took over the lower body.
template<size_t N>
inline bool animate(Ped p, Actor& a, Time now, Reaction kind, const Pair (&choices)[N]) {
    const bool legs = kind == Reaction::Backward;
    auto& m = a.motion;
    if (m.kind != kind) {
        m.stop(p);
        m.kind = kind;
    }
    if (m.dict) {
        if (now < m.check) return true;
        const bool visibleClip = ENTITY::IS_ENTITY_PLAYING_ANIM(p, static_cast<int>(m.dict),
                                                            static_cast<int>(m.clip), 1) != FALSE;
        const bool rising = legs && now >= m.started + 540 &&
                            (TASK::IS_PED_GETTING_UP(p) || posture(p, a) == 1);
        // The streaming request can finish well before playback starts.
        // Keep polling the primary task instead of replacing it at 320 ms.
        if (!m.confirmed && !visibleClip && !rising && now - m.started < 2000) {
            m.check = now + 100;
            return true;
        }
        if (visibleClip && !rising) {
            if (!m.reported) logLine(legs ? "GTA VI Realism: backward crawl playback confirmed." :
                                             "GTA VI Realism: neck animation playback confirmed.");
            m.reported = m.confirmed = true;
            m.check = now + 190;
            return true;
        }
        // Interrupted working clips get another chance. For rejected
        // requests try a different pair, then back off for this actor.
        const bool retry = m.confirmed && !rising && now - m.started >= 850;
        if (visibleClip && nativeExists(0x2BF15FF56800C95Eull))
            TASK::STOP_ANIM_TASK(p, static_cast<int>(m.dict), static_cast<int>(m.clip), .15f);
        m.dict = m.clip = 0;
        m.confirmed = false;
        if (!retry) ++m.choice;
    }
    if (now < m.retry) return false;
    m.waiting = false;
    // Let a streaming request finish before advancing.
    for (; m.choice < N; ++m.choice) {
        const auto candidate = choices[m.choice];
        const auto status = stream(candidate.dict, now);
        if (status == Stream::Missing) continue;
        if (status == Stream::Loading) {
            m.waiting = true;
            return false;
        }
        Animation anim;
        anim.dict = candidate.dict;
        anim.clip = candidate.clip;
        anim.speed = legs ? .82f : 1.f;
        if (!legs) {
            if (now + 180 >= a.injury.bleedUntil) return false;
            anim.duration = static_cast<int>(a.injury.bleedUntil - now);
        }
        if (legs) a.leaveFloor(p);
        if (legs && a.slowed) {
            PED::_FAKE_SET_PED_LOCO_INJURED(p, FALSE, 0.f);
            a.slowed = false;
        }
        if (legs && (PED::IS_PED_FLEEING(p) || TASK::IS_PED_GETTING_UP(p) || TASK::IS_PED_WALKING(p)))
            TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        if (a.limited) {
            a.unlimit(p);
            PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
        }
        vh::invoke<void>(play, p, reinterpret_cast<Any>(&anim));
        m.dict = anim.dict;
        m.clip = anim.clip;
        m.started = now;
        m.check = now + 150;
        return true;
    }
    if (!m.retry) {
        if (legs) logLine(m.started ? "GTA VI Realism: crawl loaded but playback failed. Ground physics." :
                                     "GTA VI Realism: crawl dictionaries missing or not loaded. Ground physics.");
        else logLine("GTA VI Realism: neck clips unavailable or interrupted. Using hand targets.");
    }
    m.choice = 0;
    m.retry = now + (legs ? 2200 : 650);
    return false;
}

// Timed physics never changes health, minimum injury level, death
// permissions or the game's bleed-out duration. Stop at our own deadline.
inline bool relax(Ped p, int ms) {
    if (!nativeExists(fall)) return false;
    Relax request;
    request.minMs = request.maxMs = std::clamp(ms, 1, 10000);
    return vh::invoke<BOOL>(fall, p, reinterpret_cast<Any>(&request)) != FALSE;
}

inline void preload(Time now) {
    for (const auto& pair : backward) stream(pair.dict, now);
}

inline void hold(Ped p, Actor& a) {
    a.limit(p, 0.f);
    if (!a.floor) {
        PED::SET_PED_MOVE_RATE_OVERRIDE(p, 0.f);
        a.floor = true;
    }
}
}

// Awake actors with two injured legs get first use of the primary task.
// A failed clip can only trigger another fall if they actually get up.
inline void grounded(Ped p, Actor& a, Time now, bool lasting) {
    if (!lasting && now < a.nextFloor) return;
    if (!PED::IS_PED_ON_FOOT(p) && PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) {
        a.endReaction(p);
        a.leaveFloor(p);
        a.unlimit(p);
        return;
    }
    const bool physics = PED::IS_PED_RAGDOLL(p) != FALSE;
    if (lasting) {
        a.protectReaction(p);
        if (physics) {
            if (a.motion.dict) a.motion.stop(p);
            ground::preload(now);
        } else if (ground::animate(p, a, now, Reaction::Backward, ground::backward)) {
            return;
        }
    }
    const bool first = !a.floor;
    ground::hold(p, a);
    a.nextFloor = now + 500;
    if (physics || now < a.nextFall || ((!first || lasting) && !ground::upright(p, a))) return;
    if (PED::IS_PED_FLEEING(p) || TASK::IS_PED_GETTING_UP(p))
        TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    if (lasting && !a.standingFallback) {
        logLine("GTA VI Realism: detected a get-up attempt after both legs were injured.");
        a.standingFallback = true;
    }
    const int ms = lasting ? 950 : static_cast<int>(a.injury.downUntil - now);
    if (!ground::relax(p, ms)) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    a.nextFall = now + 700;
}
