#pragma once
#include "scene.hpp"

namespace realism {
inline Vector3 directionPoint(Vector3 here, Vector3 forward, int direction) {
    // -1 is the player's left, +1 their right.
    here.x += direction * 34.f * forward.y;
    here.y -= direction * 34.f * forward.x;
    return here;
}

class Interview {
    Vector3 site{}, firstShot{};
    Time possibleStart = 0;
    Ped speaker{};
    Time until = 0, askUntil = 0, replyUntil = 0;
    bool seenWanted = false, backup = false;
    int answer = 0, spoken = 0;
public:
    bool asking() const { return speaker.valid(); }
    void key(DWORD vk) {
        if (asking() && !answer && (vk == VK_LEFT || vk == VK_RIGHT))
            answer = vk == VK_LEFT ? -1 : 1;
    }
    void draw(Time now) const {
        if (asking()) {
            blockGameKey(VK_LEFT);
            blockGameKey(VK_RIGHT);
            drawRect(.282f, .773f, .436f, .091f, 0x101324D8);
            drawText("Officer   /   Did you see anyone run away?", .5f, .783f, .024f, 0xFFFFFFFF, 1);
            drawText("[Left]  They went left.        [Right]  They went right.", .5f, .822f, .021f, 0x87EAD9FF, 1);
        } else if (replyUntil > now) {
            drawText(spoken < 0 ? "They ran off to my left." : "They ran off to my right.",
                     .5f, .79f, .024f, 0xFFFFFFFF, 1);
            drawText(backup ? "Officer   /   Come on, let's check it out." : "Officer   /   I'll take a look.",
                     .5f, .826f, .021f, 0x87EAD9FF, 1);
        }
    }

    // Only called on the existing witness survey. An indoor hold-up is
    // the closest observable signal for a store robbery on this build.
    void survey(Ped player, const Actors& actors, Vector3 origin, Time sample, Time now,
                bool holdUp, bool seenByCop, bool shot, bool deferred, int wanted, int previous) {
        // Shooting a camera can start a search just before targeting the clerk.
        // Remember the location briefly. A shot by itself never opens a prompt.
        if (!until && shot && previous == 0 && !seenByCop) {
            firstShot = origin;
            possibleStart = now + 12000;
        }
        if (seenByCop && (holdUp || shot)) possibleStart = 0;
        const bool sameScene = now < possibleStart && distance2(firstShot, origin) < 225.f;
        if (!until && holdUp && (previous == 0 || sameScene) && !seenByCop &&
            nativeExists(0xA89B909E4BE89767ull) && INTERIOR::GET_INTERIOR_FROM_ENTITY(player) > 0) {
            *this = {};
            site = origin;
            until = now + 90000;
        }
        if (!until) return;
        if (now >= until || distance2(origin, site) > 35.f*35.f ||
            (seenByCop && (holdUp || shot)) || (asking() && (shot || now >= askUntil))) {
            *this = {};
            return;
        }
        if (deferred) return;
        if (!wanted) {
            if (seenWanted) *this = {};
            return;
        }
        seenWanted = true;
        if (nativeExists(0xAD75FD1766BA5C1Dull) &&
            LAW::_HAS_PLAYER_BEEN_FOUND_BY_LAW_ACTIVE_SEARCH(player, 0, FALSE)) {
            *this = {};
            return;
        }
        if (shot || !PED::IS_PED_ON_FOOT(player) || WEAPON::IS_PED_ARMED(player, 7)) {
            if (asking()) *this = {};
            return;
        }

        Ped nearest{}, partner{};
        float best = 14.f*14.f;
        for (auto& [p, a] : actors) {
            if (!a.police || sample - a.lastSeen > 500 || !living(p)) continue;
            const float d2 = distance2(origin, pos(p));
            if (d2 > 25.f*25.f) continue;
            if (PED::IS_PED_IN_COMBAT(p, player)) {
                *this = {};
                return;
            }
            if (a.yielded || a.injury.hurt() || !PED::IS_PED_ON_FOOT(p)) continue;
            if ((!asking() || p == speaker) && d2 < best &&
                ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(p, player, FALSE, FALSE)) {
                if (nearest.valid()) partner = nearest;
                nearest = p;
                best = d2;
            } else if (p != speaker) partner = p;
        }
        if (!nearest.valid()) {
            if (asking()) *this = {};
            return;
        }
        if (!asking()) {
            speaker = nearest;
            askUntil = now + 10000;
            TASK::TASK_TURN_PED_TO_FACE_ENTITY(speaker, player, 9700, 0.f, 0.f, 0.f);
            return;
        }
        if (!answer) return;
        const auto goal = directionPoint(origin, ENTITY::GET_ENTITY_FORWARD_VECTOR(player), answer);
        auto send = [&](Ped p) {
            TASK::TASK_GO_TO_COORD_ANY_MEANS(p, goal, 2.f, Entity{}, FALSE, 0, -1.f);
        };
        send(speaker);
        if (partner.valid()) send(partner);
        backup = partner.valid();
        spoken = answer;
        replyUntil = now + 3000;
        until = askUntil = 0;
        speaker = {};
        answer = 0;
    }
};
}
