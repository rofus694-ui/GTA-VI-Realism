// Included from scene.hpp. No health drop is possible on a dead ped.
// Only consume new player damage after the original death has been recorded.
inline void recordDeath(Ped p, Actor& a, Time sample) {
    if (a.corpse) return;
    a.endReaction(p);
    a.sleeping = false;
    a.corpse = true;
    a.deathTime = sample;
    a.health = 0;
    a.closePose = a.subtitle = false;
    a.nextHealthCheck = sample + 500;
    ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(p);
}

using LimbEffect = bool (*)(Ped, Ped, uint64_t);
inline bool afterDeath(Ped player, Ped p, Actor& a, Time shot, Time sample, Hash weapon,
                       LimbEffect apply = limbs::apply) {
    if (!a.corpse || !weapon || !shot || shot <= a.deathTime || sample - shot > 450 ||
        shot == a.sampledFire || !exists(p) || !ENTITY::IS_ENTITY_DEAD(p) ||
        !ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, player, FALSE, FALSE)) return false;
    const auto part = damageBone(p);
    if (!part) return false;
    a.sampledFire = shot;
    ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(p);
    if (!WEAPON::IS_WEAPON_SHOTGUN(weapon)) return false;
    const auto bit = limbMask(part);
    if (!(bit & 0x7E00ull) || (a.removed & bit) || p == player) return false;
    if (!apply(p, player, bit)) return false;
    a.removed |= bit;
    a.lastBone = part;
    return true;
}

inline bool addsRegion(const Injury& i, Hash part, Hit hit) {
    if (hit == Hit::LeftLeg) return !i.left;
    if (hit == Hit::RightLeg) return !i.right;
    if (hit != Hit::LeftArm && hit != Hit::RightArm) return false;
    auto test = i;
    test.noteArm(hit, part);
    return (hit == Hit::LeftArm ? !i.leftArm : !i.rightArm) ||
           test.leftElbow != i.leftElbow || test.rightElbow != i.rightElbow;
}

// If a flattened health reading masks a fresh impact, look for a changed
// bone on the injured NPC. Only run while recently targeted or shooting.
inline Hash extraRegion(Ped player, Ped p, const Actor& a, bool freshShot, bool focused) {
    if ((!a.injury.hurt() && !(freshShot && focused)) || (!freshShot && !focused) ||
        !ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, player, FALSE, FALSE)) return 0;
    const Hash bone = damageBone(p);
    if (!bone || bone == a.lastBone) return 0;
    const Hit hit = resolveHit(p, bone);
    if (!a.injury.hurt() && hit == Hit::Neck) return bone;
    return addsRegion(a.injury, bone, hit) ? bone : 0;
}
