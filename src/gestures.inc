// Procedural arm targets based on the two three-view references.
// Offsets are in metres from the chest (or the base of the neck), with
// positive X toward the actor's right. Avoid targeting the other moving hand.
namespace gesture {
enum class Style { Hand, Elbow, Both, Neck };
inline Style style(const Injury& i) {
    if (i.neck) return Style::Neck;
    if (i.leftElbow && i.rightElbow) return Style::Both;
    if (i.leftElbow || i.rightElbow) return Style::Elbow;
    if (i.leftArm && i.rightArm) return Style::Both;
    return Style::Hand;
}
inline Vector3 target(const Injury& i, bool left, Time elapsed) {
    const auto kind = style(i);
    const float side = left ? -1.f : 1.f;
    const float t = static_cast<float>(std::min<Time>(elapsed, 650)) / 650.f;
    const float recoil = (1.f - t) * (1.f - t);
    const float motion = .011f * std::sin(static_cast<float>(elapsed % 2000) * .0062831853f);
    if (kind == Style::Neck)
        return {side * .045f, .105f + recoil * .055f, (left ? -.035f : .012f) + motion};
    if (kind == Style::Both)
        return {-side * .105f, left ? .23f : .18f, (left ? -.17f : -.25f) + motion};
    const bool injured = kind == Style::Elbow ? (left == i.leftElbow) : (left == i.leftArm);
    if (kind == Style::Elbow) {
        if (injured) return {side * (-.13f + .29f*recoil), .20f, -.295f + motion};
        return {-side * .15f, .175f, -.195f + motion};
    }
    // The unaffected palm comes up underneath the injured wrist.
    if (injured) return {side * (.018f + .31f*recoil), .275f, -.135f + motion};
    return {-side * .065f, .233f, -.215f + motion};
}
inline int bone(Ped p, int& cache, std::initializer_list<Hash> candidates) {
    if (cache == -2) {
        cache = -1;
        for (auto h : candidates) {
            const int index = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(p, static_cast<int>(h));
            if (index > 0) { cache = index; break; }
        }
    }
    return cache;
}
inline Vector3 world(Vector3 anchor, Vector3 forward, Vector3 offset) {
    return {anchor.x + offset.x*forward.y + offset.y*forward.x,
            anchor.y - offset.x*forward.x + offset.y*forward.y, anchor.z + offset.z};
}
}

inline void pose(Ped p, Actor& a, Time now) {
    if (!a.closePose || !exists(p)) return;
    static const bool supported = nativeExists(0x903113263CD8863Eull) &&
        nativeExists(0x3893EDB145357016ull) && nativeExists(0xCB97E35A7D305AF1ull);
    if (!supported) return;
    const auto& i = a.injury;
    if (!a.poseStart) a.poseStart = now;
    const auto elapsed = now - a.poseStart;
    int index = -1;
    if (i.neck) index = gesture::bone(p, a.neckIndex,
        {tag("skel_neck_1"), tag("skel_neck0"), tag("skel_neck1"), tag("skel_neck")});
    const bool neckFallback = i.neck && index < 0;
    if (index < 0) index = gesture::bone(p, a.chestIndex, {tag("skel_spine3"), tag("skel_spine2")});
    const auto origin = pos(p);
    Vector3 anchor = index >= 0 ? ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, index) : origin;
    if (index < 0 || distance2(origin, anchor) > 4.f || distance2(origin, anchor) < .001f) {
        anchor = origin;
        anchor.z += i.neck ? .57f : .36f;
        index = -1;
    } else if (neckFallback) anchor.z += .17f;
    const auto forward = ENTITY::GET_ENTITY_FORWARD_VECTOR(p);
    const bool probe = elapsed >= 600 && now >= a.poseProbe;
    bool matched = false;
    for (int j = 0; j < 2; ++j) {
        const bool left = j == 0;
        if (a.removed & (left ? 0x38ull : 0x1C0ull)) continue;
        const auto offset = gesture::target(i, left, elapsed);
        const auto goal = gesture::world(anchor, forward, offset);
        if (a.poseVariant == 1 && index >= 0)
            PED::SET_IK_TARGET(p, 3+j, p, index, offset, 0, 100, 160);
        else
            PED::SET_IK_TARGET(p, 3+j, Ped{}, -1, goal, a.poseVariant == 2 ? 0 : 1, 100, 160);
        if (probe) {
            const int wrist = gesture::bone(p, a.wrist[j], {left ? tag("skel_l_hand") : tag("skel_r_hand")});
            if (wrist >= 0) {
                const auto hand = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(p, wrist);
                matched |= distance2(hand, goal) < .13f * .13f;
            }
        }
    }
    if (probe) {
        a.poseVerified = matched;
        if (!matched && a.poseVariant < 2) ++a.poseVariant;
        a.poseProbe = now + (matched ? 1200 : 650);
    }
}
