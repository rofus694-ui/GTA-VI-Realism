#include "law.hpp"
#include "superhero.hpp"
#include "story.hpp"

#include <string>
#include <cstdio>

namespace realism {
namespace {
Settings settings;
Actors actors;
Law law;
hero::Power power;
bool toggleRequested = false, injuryPanel = false;
Time lastFire = 0;
Hash lastGun = 0;
Ped active{};
Time nextNearby = 0, nextCleanup = 0;
StoryGate story;

void readSettings(const wchar_t* path) {
    auto get = [&](const wchar_t* key, int fallback, int low = 0, int high = 1) {
        return std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Realism", key, fallback, path)), low, high);
    };
    settings.witnesses = get(L"Witnesses", 1) != 0;
    settings.interviews = get(L"Interviews", settings.witnesses ? 1 : 0) != 0;
    settings.radio = get(L"Radio", 1) != 0;
    settings.defense = get(L"Defense", settings.radio || settings.witnesses ? 1 : 0) != 0;
    settings.cars = get(L"Cars", 1) != 0;
    settings.sounds = get(L"Sounds", 1) != 0;
    settings.intervene = get(L"Intervene", 0) != 0;
    settings.intimidation = get(L"Intimidation", 1) != 0;
    settings.injuries = get(L"Injuries", 1) != 0;
    settings.movement = get(L"Movement", 1) != 0;
    settings.arms = get(L"Arms", 1) != 0;
    settings.pain = get(L"Pain", 1) != 0;
    settings.shotgun = get(L"Shotgun", 1) != 0;
    settings.neck = get(L"Neck", 1) != 0;
    settings.superhero = get(L"Superhero", 1) != 0;
    const int key = get(L"HeroKey", VK_F2, 0, 255);
    settings.heroKey = allowedKey(key) ? key : VK_F2;
    settings.delay = get(L"Delay", 5, 1, 15);
    settings.hearing = get(L"Hearing", 65, 10, 120);
    settings.distanceCm = get(L"DistanceCm", 100, 50, 500);
    settings.alone = get(L"Alone", 10, 0, 100);
    settings.group = get(L"Group", 50, 0, 100);
    settings.blackout = get(L"Blackout", 35, 0, 100);
    settings.fatality = get(L"Fatality", 70, 0, 100);

}

void onKey(DWORD key, WORD, BYTE, BOOL, BOOL alt, BOOL repeated, BOOL released) {
    if (!alt && !repeated && !released && settings.injuries &&
        key == static_cast<DWORD>(settings.statusKey())) injuryPanel = !injuryPanel;
    if (!alt && !repeated && !released && settings.interviews) law.interview.key(key);
    if (settings.superhero && key == static_cast<DWORD>(settings.heroKey) &&
        !alt && !repeated && !released) toggleRequested = true;
}

void reset() {
    power.stop();
    breath::stop();
    toggleRequested = false;
    lastFire = lastGun = 0;
    law.reset(actors);
    for (auto& [p, a] : actors) a.release(p);
    actors.clear();
    ground::reset();
    active = {};
    story = {};
    nextNearby = nextCleanup = 0;
}

void drawInjuries(Ped focus, Time now, Time sample) {
    const Actor* view = nullptr;
    for (const auto& [p, a] : actors) {
        if (p == focus) { view = &a; break; }
        if (a.lastWound && sample - std::max(a.lastSeen, a.lastInjuryCheck) < 5000 &&
            (!view || a.lastWound > view->lastWound)) view = &a;
    }
    const char* mode = "Aim at an NPC to inspect injuries";
    char info[112]{};
    if (view) {
        const auto& a = *view;
        const auto& i = a.injury;
        const char* arms = i.leftElbow || i.rightElbow ? "Elbow" : i.arms() ? "Hand" : "None";
        const char* legs = i.legs() == 2 ? "Both" : i.left ? "Left" : i.right ? "Right" : "None";
        std::snprintf(info, sizeof info, "Legs  %s     Arms  %s     Bone  %08X", legs, arms,
                      static_cast<unsigned>(a.lastBone));
        if (a.corpse) mode = "Deceased";
        else if (i.wake > now) {
            mode = "Unconscious";
            std::snprintf(info, sizeof info, "Legs  %s     Arms  %s     Wake in  %llu s", legs, arms,
                          static_cast<unsigned long long>((i.wake - now + 999) / 1000));
        } else if (i.panicUntil && i.willCollapse) {
            mode = "Injured   /   blackout pending";
        } else if (i.neck) {
            if (a.motion.confirmed) mode = a.neckLow ? "Neck   /   ground clip playing" : "Neck   /   standing clip playing";
            else if (a.motion.waiting || a.motion.dict) mode = "Neck   /   checking clip";
            else if (a.neckLow) mode = "Neck   /   ground physics";
            else mode = a.poseVerified ? "Neck   /   hand in place" : "Neck   /   reaching";
        } else if (i.grounded(settings)) {
            if (a.motion.confirmed) mode = "Backward crawl   /   playing";
            else if (a.motion.dict || a.motion.waiting) mode = "Checking backward crawl";
            else mode = "Ground physics";
        } else if (i.arms() && settings.arms)
            mode = a.poseVerified ? "Injury pose   /   hand in place" : "Injury pose   /   unconfirmed";
        else if (i.legs()) mode = "One leg recorded";
        else mode = i.hurt() ? "Injury recorded" : "No injury recorded";
    }
    drawRect(.036f,.152f,.316f,.112f,0x151124E6);
    drawRect(.036f,.152f,.004f,.112f,0xFF7795FF);
    drawText(settings.statusKey() == VK_F6 ? "INJURIES    /    F6" : "INJURIES    /    F7",
             .052f,.164f,.016f,0xFF91A9FF,0);
    drawText(mode,.052f,.191f,.021f,0xFFFFFFFF,0);
    drawText(info,.052f,.226f,.016f,0xD5D0E8FF,0);
}

void observe(Ped p, Time now) {
    auto entry = actors.find(p);
    if (entry == actors.end()) {
        if (!npc(p)) return;
        const bool dead = ENTITY::IS_ENTITY_DEAD(p) != FALSE;
        if (dead && !(settings.injuries && settings.shotgun)) return;
        auto& a = actors[p];
        if (dead) {
            a.lastSeen = now;
            recordDeath(p, a, now);
            return;
        }
        a.police = officer(p);
        a.health = ENTITY::GET_ENTITY_HEALTH(p);
        a.lastSeen = now;
        a.nextHealthCheck = now + (actors.size() % 5) * 25;
    } else {
        entry->second.lastSeen = now;
    }
}

// Injury deadlines use active real time, so 5% world speed cannot turn
// a ten-second blackout into a 200-second wait. Police use the game clock.
struct RecoveryClock {
    Time elapsed = 1, previous = 0;
    Time advance(Time sample, bool advancing) {
        // At high frame rates the scaled timer may tick less than once
        // per frame. Count brief duplicate timestamps on the next tick.
        if (!advancing && previous && sample - previous < 100) return elapsed;
        if (advancing && previous && sample - previous < 2000) elapsed += sample - previous;
        previous = sample;
        return elapsed;
    }
};
void update(Ped player, Time sample, Time gameTime, Time now) {
    auto& s = settings;
    if (toggleRequested) {
        toggleRequested = false;
        power.toggle();
    } else power.update();
    if (power.enabled()) power.onFoot(player, sample);
    if (!s.usesActors()) return;
    const bool nativeShot = (s.injuries || s.lawEnabled()) && PED::IS_PED_SHOOTING(player) != FALSE;
    if (s.injuries && nativeShot) {
        lastFire = sample;
        lastGun = equippedWeapon(player);
    }
    const Ped focus = targetPed();
    const bool firstTargetShot = s.injuries && nativeShot && focus.valid() && !actors.contains(focus);
    if (focus.valid()) {
        observe(focus, sample);
        if (s.injuries && actors.contains(focus)) actors.at(focus).priorityUntil = sample + 400;
    }
    const Ped target = focus.valid() && living(focus) ? focus : Ped{};
    const bool aimed = s.intimidation && actors.contains(target) && living(target) && WEAPON::IS_PED_ARMED(player, 6);
    if (sample >= nextNearby && (s.injuries || s.lawEnabled() || target.valid())) {
        std::array<Ped,512> list{};
        const auto count = nearby(player, list);
        for (size_t i = 0; i < count; ++i) {
            if (list[i] != player && list[i].valid()) observe(list[i], sample);
        }
        nextNearby = sample + (target.valid() || nativeShot ? 170 : 350);
    }
    const bool freshShot = lastFire && sample - lastFire <= 450;
    bool warning = false;
    for (auto& [p, a] : actors) {
        auto& i = a.injury;
        if (a.corpse) {
            // A downed actor can leave the nearby list and later return
            // alive. Restore their saved sides only for this same handle.
            if (i.grounded(s) && sample >= a.nextHealthCheck && living(p)) {
                a.corpse = false;
                a.health = ENTITY::GET_ENTITY_HEALTH(p);
                a.nextFall = a.nextFloor = 0;
            } else {
                if (i.grounded(s) && sample >= a.nextHealthCheck) a.nextHealthCheck = sample + 500;
                if (s.shotgun && freshShot && (p == focus || sample - a.lastSeen < 30000))
                    afterDeath(player, p, a, lastFire, sample, lastGun);
                continue;
            }
        }
        const bool recent = sample - a.lastSeen <= 650;
        if (a.lastAim && ((!aimed || p != target) || sample - a.lastAim > 300)) a.finishHoldUp(p);
        if (a.isolatedUntil && gameTime >= a.isolatedUntil) a.isolatedUntil = 0;
        const bool checkShot = freshShot && a.sampledFire != lastFire && i.hurt() && sample - a.lastSeen < 3000;
        if (!recent && !checkShot && !i.occupied() && !i.bleedUntil && !i.grounded(s)) continue;
        if (!s.injuries && !a.isolatedUntil) continue;
        if (!checkShot && p != focus && sample >= a.priorityUntil && sample < a.nextHealthCheck &&
            !i.due(now)) {
            if (a.closePose && (recent || i.neck)) pose(p, a, now);
            warning |= recent && a.subtitle;
            continue;
        }
        a.nextHealthCheck = sample + (i.grounded(s) && recent ? 75 : 130);
        if (!exists(p)) continue;
        // The nearby-ped list can omit an incapacitated character.
        // Keep watching their recovery while the player is still close.
        if (!recent && i.grounded(s) && !i.occupied() && !i.bleedUntil &&
            distance2(pos(player), pos(p)) > 80.f * 80.f) {
            if (a.motion.dict || a.ownsEventBlock) a.endReaction(p);
            a.leaveFloor(p);
            a.unlimit(p);
            a.nextHealthCheck = sample + 1500;
            continue;
        }
        // Never interrupt the targeted NPC's handover, a police response
        // or a ground reaction just because there was an earlier robbery.
        if (p != target && !a.lastAim && !a.threatened && !a.police && now >= a.nextPhoneCheck &&
            (a.isolatedUntil || (i.arms() && s.arms)) && !i.occupied() && !i.grounded(s) && living(p) &&
            PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(p, FALSE) && PED::IS_PED_ON_FOOT(p)) {
            TASK::TASK_FLEE_PED(p, player, 0, 0);
            a.nextPhoneCheck = now + 2500;
        }
        if (!s.injuries) continue;

        int hp = ENTITY::GET_ENTITY_HEALTH(p);
        if (!i.neck && hp > 0 && hp == a.health) {
            // On a snap shot the first health sample may already include
            // the damage. Only accept this on the firing frame with both
            // the targeted handle and player damage recorded by the game.
            const bool snap = firstTargetShot && p == focus;
            const auto part = extraRegion(player, p, a, checkShot || snap,
                                          p == focus || sample < a.priorityUntil);
            if (part) {
                a.sampledFire = lastFire;
                wound(player, p, a, hp, s, now, freshShot ? lastGun : 0, part);
                hp = ENTITY::GET_ENTITY_HEALTH(p);
                a.health = hp;
            }
        }
        if (!i.neck && hp < a.health && a.health > 0) {
            const bool fatal = hp <= 0 || ENTITY::IS_ENTITY_DEAD(p);
            const bool playerHit = (fatal && PED::GET_PED_SOURCE_OF_DEATH(p) == player) ||
                ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, player, FALSE, FALSE);
            const bool targetedShot = freshShot && (p == focus || sample < a.priorityUntil);
            if ((playerHit || targetedShot || ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED(p)) &&
                (fatal || !PED::IS_PED_IN_MELEE_COMBAT(p))) {
                Hash weapon = 0;
                if ((playerHit || targetedShot) && freshShot) weapon = lastGun;
                if (!weapon && playerHit && fatal) {
                    const Hash cause = PED::GET_PED_CAUSE_OF_DEATH(p);
                    if (cause && WEAPON::IS_WEAPON_VALID(cause)) weapon = cause;
                }
                if (!weapon && playerHit && sample < a.priorityUntil && WEAPON::IS_PED_ARMED(player, 6))
                    weapon = equippedWeapon(player);
                if (weapon) a.sampledFire = lastFire;
                wound(player, p, a, hp, s, now, weapon);
                hp = ENTITY::GET_ENTITY_HEALTH(p);
            }
        }
        a.health = hp;
        if (hp > 0 && i.hurt() && !ENTITY::IS_ENTITY_DEAD(p)) {
            a.lastInjuryCheck = sample;
            updateInjury(player, p, a, now, s, aimed && p == target);
            if (a.closePose && (recent || i.neck)) pose(p, a, now);
            warning |= recent && a.subtitle;
        } else {
            a.closePose = a.subtitle = false;
            if (a.ownsEventBlock || a.motion.dict) a.endReaction(p);
            if (a.floor) a.leaveFloor(p);
            a.sleeping = a.sleepPhysics = false;
            if (s.shotgun && (hp <= 0 || i.hurt()) && ENTITY::IS_ENTITY_DEAD(p)) recordDeath(p, a, sample);
        }
    }
    if (aimed && !actors.at(target).recovered && actors.at(target).health > 0) {
        const float meters = s.distanceCm / 100.f;
        auto& civilian = actors.at(target);
        if (!civilian.police && !nativeShot && distance2(pos(player), pos(target)) <= meters * meters)
            confront(player, target, civilian, actors, sample, s);
    }
    if (s.lawEnabled())
        law.update(player, target, actors, sample, gameTime, s, nativeShot);
    if (s.interviews) law.interview.draw(gameTime);
    if (s.injuries && injuryPanel) drawInjuries(focus, now, sample);
    if (warning && !law.interview.asking())
        drawText("I... I'm going to pass out...", .5f, .875f, .023f, 0xFFFFFFFF, 1);
    if (sample >= nextCleanup) {
        std::erase_if(actors, [&](const auto& entry) {
            const Actor& a = entry.second;
            // Recent, healthy handles are already checked by the sampler.
            if (sample - a.lastSeen <= 650 && a.health > 0) return false;
            if (!exists(entry.first)) return true;
            if (a.corpse) return sample - std::max(a.lastSeen, a.deathTime) > 30000;
            if (ENTITY::IS_ENTITY_DEAD(entry.first)) return a.health <= 0 || sample - a.lastSeen > 650;
            return !a.recovered && !a.injury.hurt() && !a.yielded && !a.isolatedUntil && sample - a.lastSeen > 15000;
        });
        nextCleanup = sample + 1500;
    }
}

void run() {
    if (!settings.enabled()) {
        logLine("GTA VI Realism 0.9: all features off. Script stopped before gameplay checks.");
        return;
    }
    if (getGameVersion() != 1794606036 || !nativeExists(0x8173B594DC070A03ull) ||
        !nativeExists(0x42615B6328A69F09ull) || !nativeExists(0xC6E004E4798B2EC7ull)) {
        showNotification("GTA VI Realism requires Xbox Series 1.0.2.1.");
        return;
    }
    if (settings.injuries && settings.shotgun && !limbs::connect(reinterpret_cast<uintptr_t>(getGameBase())))
        logLine("GTA VI Realism: unsupported limb effect layout. Shotgun effects disabled.");
    if (settings.superhero && nativeExists(0xAF7AB7A9697D509Full) &&
        nativeExists(0x3D2CC1941DB023F0ull) && nativeExists(0xB916583434FD0762ull)) {
        const auto image = reinterpret_cast<uintptr_t>(getGameBase());
        const auto timing = hero::Timing::locate(image);
        const auto motion = timing.minimum && nativeExists(0x5AF5C62EF7A407F0ull) &&
            nativeExists(0xA61F8F084BE6748Aull) ? hero::PlayerMotion::locate(image) : hero::PlayerMotion{};
        if (!motion.image) logLine("GTA VI Realism: unsupported player movement layout.");
        power.connect(timing, motion);
    }
    if (settings.superhero || settings.interviews || settings.injuries) keyboardHandlerRegister(onKey);
    showNotification("GTA VI Realism 0.9  /  Made By Rofus");
    uint32_t previous = 0;
    Time now = 1;
    RecoveryClock timer;
    for (;;) {
        if (settings.injuries) blockGameKey(settings.statusKey());
        if (settings.superhero) blockGameKey(settings.heroKey);
        if (!settings.usesActors() && !power.enabled() && !toggleRequested) {
            scriptWait(0);
            continue;
        }
        const auto game = static_cast<uint32_t>(MISC::GET_GAME_TIMER());
        const bool advancing = previous && game != previous && game - previous < 60000u;
        if (advancing) now += game - previous;
        previous = game;
        const auto player = PLAYER::PLAYER_PED_ID();
        const bool ready = !DLC::GET_IS_LOADING_SCREEN_ACTIVE() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()
            && living(player) && protagonist(player);
        if (!ready || player != active) {
            if (active.valid()) reset();
            if (ready) active = player;
        }
        const Time sample = GetTickCount64();
        if (ready && CAM::IS_SCREEN_FADED_IN() && CAM::IS_GAMEPLAY_CAM_RENDERING() && story.freeRoam(sample))
            update(player, sample, now, timer.advance(sample, advancing));
        else {
            timer.previous = 0;
            law.reset(actors);
            // Don't leave temporary damage protection on during scripted scenes.
            for (auto& [p, a] : actors) {
                if ((a.ownsEventBlock || a.motion.dict || a.limited) && exists(p)) {
                    a.endReaction(p);
                    a.leaveFloor(p);
                    a.unlimit(p);
                    a.endSleep(p);
                }
                if (a.lastAim) a.finishHoldUp(p);
            }
            if (power.enabled()) power.stop();
            toggleRequested = false;
        }
        scriptWait(0);
    }
}

void script() {
    wchar_t file[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(GetModuleHandleW(L"ViceHook.dll"), file, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    std::wstring path(file);
    path.resize(path.find_last_of(L"\\/") + 1);
    path += L"GTAVIRealism.ini";
    readSettings(path.c_str());
    run();
}
}
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        scriptRegister(module, realism::script);
        unloadHandlerRegister(module, realism::reset);
    } else if (reason == DLL_PROCESS_DETACH && !reserved) {
        if (realism::settings.superhero || realism::settings.interviews || realism::settings.injuries) keyboardHandlerUnregister(realism::onKey);
        scriptUnregister(module);
    }
    return TRUE;
}
