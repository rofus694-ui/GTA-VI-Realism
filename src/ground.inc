// Included by scene.hpp inside namespace realism.
// 1.0.2.1 task layouts from the VISE ped task notes (links in README).
namespace ground {
constexpr Hash dictionary = tag("move_crawl");
constexpr Hash forward = tag("onfront_fwd");
constexpr uint64_t play = 0xB818030E885E113Aull;
constexpr uint64_t fall = 0x54B629567F80CD9Aull;
constexpr uint64_t minimum = 0xD4284D0DB6C62766ull;

struct alignas(16) Animation {
    uint64_t reserved = 0;
    Hash dict = dictionary, clip = forward;
    float phase = 0.f, speed = .55f, weight = 1.f;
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

// The older crawl dictionary is only a candidate. Never stream a missing
// dictionary, wait on the script thread or install animation assets.
enum class Clip { Unknown, Loading, Ready, Absent };
inline Clip state = Clip::Unknown;
inline bool requested = false;
inline Time requestedAt = 0;
inline void reset() {
    if (requested) STREAMING::REMOVE_ANIM_DICT(static_cast<int>(dictionary));
    requested = false;
    state = Clip::Unknown;
}
inline bool available(Time now) {
    const auto id = static_cast<int>(dictionary);
    if (state == Clip::Unknown) {
        if (!nativeExists(play) || !nativeExists(0x593B6EB7211B62A3ull) ||
            !nativeExists(0xF280EAF2AC80BB34ull) || !nativeExists(0xFF64BF35D8009017ull) ||
            !nativeExists(0xCDE06B4B579D5D52ull) || !nativeExists(0xAC5CC2B9B89CEBAFull) ||
            !STREAMING::DOES_ANIM_DICT_EXIST(id)) {
            state = Clip::Absent;
            logLine("GTA VI Realism: crawl dictionary unavailable. Using ground injury and recovery checks.");
            return false;
        }
        STREAMING::REQUEST_ANIM_DICT(id);
        requested = true;
        requestedAt = now;
        state = Clip::Loading;
    }
    if (state == Clip::Loading) {
        if (STREAMING::HAS_ANIM_DICT_LOADED(id)) state = Clip::Ready;
        else if (now - requestedAt >= 3000) state = Clip::Absent;
    }
    return state == Clip::Ready;
}
inline bool playing(Ped p, Actor& a, Time now) {
    if (!a.crawlActive) return false;
    if (now < a.checkCrawl) return true;
    a.checkCrawl = now + 250;
    a.crawlActive = ENTITY::IS_ENTITY_PLAYING_ANIM(p, static_cast<int>(dictionary),
                                                  static_cast<int>(forward), 3) != FALSE;
    if (!a.crawlConfirmed && a.crawlActive) logLine("GTA VI Realism: crawl playback confirmed.");
    if (!a.crawlActive) logLine("GTA VI Realism: crawl inactive. Ground physics active.");
    a.crawlConfirmed = a.crawlActive;
    return a.crawlActive;
}
inline bool upright(Ped p, Actor& a) {
    if (TASK::IS_PED_GETTING_UP(p) || TASK::IS_PED_WALKING(p) ||
        TASK::IS_PED_RUNNING(p) || TASK::IS_PED_SPRINTING(p)) return true;
    // A task can jump directly from lying down to standing still.
    if (a.headIndex == -2) {
        a.headIndex = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(tag("skel_head")));
        a.footIndex = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(tag("skel_l_foot")));
        if (a.footIndex < 0) a.footIndex = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(tag("skel_r_foot")));
    }
    if (a.headIndex < 0 || a.footIndex < 0) return false;
    const auto top = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, a.headIndex);
    const auto bottom = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, a.footIndex);
    return top.z - bottom.z > 1.22f && top.z - bottom.z < 2.4f;
}
inline void stayDown(Ped p, Actor& a, Time now, bool unconscious) {
    if (now < a.nextFall) return;
    if (!a.standingFallback) {
        logLine("GTA VI Realism: stopped a get-up attempt after both legs were injured.");
        a.standingFallback = true;
    }
    if (nativeExists(fall)) {
        alignas(16) Relax request;
        if (unconscious) {
            request.minMs = static_cast<int>(std::min<Time>(a.injury.wake - now, 4000));
            request.maxMs = request.minMs + 300;
        }
        if (vh::invoke<BOOL>(fall, p, reinterpret_cast<Any>(&request))) {
            a.nextFall = now + 650;
            return;
        }
    }
    // A rejected physics request must not let an old flee task resume.
    TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    a.nextFall = now + 500;
    a.nextFloor = 0;
}
}

// Do not replace a natural ground reaction with a standing task. A separate
// recovery check stays active during blackout, wake-up and resumed free roam.
inline void grounded(Ped p, Actor& a, Time now, bool lasting) {
    if (!lasting && now < a.nextFloor) return;
    const bool ragdoll = PED::IS_PED_RAGDOLL(p) != FALSE;
    if (!ragdoll && !PED::IS_PED_ON_FOOT(p) && PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) return;
    const bool out = a.injury.wake != 0;
    if (lasting && !out && ground::playing(p, a, now)) return;
    if (lasting) a.limit(p, 0.f);
    if (now >= a.nextFloor) {
        a.nextFloor = now + 750;
        if (!a.floor && !ragdoll && PED::IS_PED_FLEEING(p))
            TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        if (nativeExists(ground::minimum)) {
            if (!a.floor && nativeExists(0x3AF3ADE13DC2D490ull))
                vh::invoke<void>(0x3AF3ADE13DC2D490ull, p, FALSE);
            vh::invoke<void>(ground::minimum, p, 5);
            if (lasting && nativeExists(0xF7BC525D02CEA2CFull))
                vh::invoke<void>(0xF7BC525D02CEA2CFull, p, 3600.f);
            a.floor = true;
        }
        PED::_FAKE_SET_PED_LOCO_INJURED(p, TRUE, 1.f);
        a.slowed = true;
    }
    if (!lasting) return;
    const bool clip = !out && !a.crawlTried && ground::available(now);
    if (ragdoll || now < a.nextFall || (!clip && !ground::upright(p, a))) return;
    if (clip) {
        a.unlimit(p);
        PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
        ground::Animation anim;
        vh::invoke<void>(ground::play, p, reinterpret_cast<Any>(&anim));
        a.crawlActive = a.crawlTried = true;
        a.checkCrawl = now + 340;
    } else {
        PED::SET_PED_MOVE_RATE_OVERRIDE(p, 0.f);
        ground::stayDown(p, a, now, out);
    }
}
