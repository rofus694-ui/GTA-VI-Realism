#include "law.hpp"
#include "superhero.hpp"

#include <string>

namespace realism {
namespace {
Settings settings;
Actors actors;
Law law;
hero::Power power;
bool toggleRequested = false;
Time lastFire = 0;
Hash lastGun = 0;
Ped active{};
Time nextNearby = 0, nextFlow = 0, nextCleanup = 0;
bool freeRoam = false;

void readSettings() {
    wchar_t file[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(GetModuleHandleW(L"ViceHook.dll"), file, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    std::wstring path(file);
    path.resize(path.find_last_of(L"\\/") + 1);
    path += L"GTAVIRealism.ini";
    auto get = [&](const wchar_t* key, int fallback, int low = 0, int high = 1) {
        return std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Realism", key, fallback, path.c_str())), low, high);
    };
    settings.witnesses = get(L"Witnesses", 1) != 0;
    settings.radio = get(L"Radio", 1) != 0;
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
    settings.fatality = get(L"Fatality", 70, 0, 100);
    settings.unconscious = get(L"Unconscious", 30, 5, 120);
}

void onKey(DWORD key, WORD, BYTE, BOOL, BOOL alt, BOOL repeated, BOOL released) {
    if (settings.superhero && key == static_cast<DWORD>(settings.heroKey) &&
        !alt && !repeated && !released) toggleRequested = true;
}

void reset() {
    power.stop();
    toggleRequested = false;
    lastFire = lastGun = 0;
    law.reset();
    for (auto& [p, a] : actors) a.release(p);
    actors.clear();
    active = {};
    nextNearby = nextCleanup = 0;
}

void observe(Ped p, Time now) {
    auto entry = actors.find(p);
    if (entry == actors.end()) {
        if (!npc(p) || ENTITY::IS_ENTITY_DEAD(p)) return;
        auto& a = actors[p];
        a.police = officer(p);
        a.health = ENTITY::GET_ENTITY_HEALTH(p);
        a.lastSeen = now;
        a.nextHealthCheck = now + (actors.size() % 5) * 25;
    } else {
        entry->second.lastSeen = now;
    }
}

void update(Ped player, Time now) {
    auto& s = settings;
    if (s.superhero) blockGameKey(s.heroKey);
    if (toggleRequested) {
        toggleRequested = false;
        power.toggle();
        nextNearby = 0;
    }
    const bool nativeShot = PED::IS_PED_SHOOTING(player) != FALSE;
    if (nativeShot) {
        lastFire = now;
        lastGun = equippedWeapon(player);
    }
    const Ped target = targetPed();
    if (target.valid()) observe(target, now);
    if (now >= nextNearby) {
        std::array<Ped,512> list{};
        const auto count = nearby(player, list);
        for (size_t i = 0; i < count; ++i) {
            if (list[i] != player && list[i].valid()) observe(list[i], now);
        }
        nextNearby = now + (target.valid() || nativeShot || power.enabled() ? 170 : 350);
    }
    const bool launched = power.enabled() && power.update(player, actors, now, hero::triggerPressed());
    const bool fired = nativeShot || launched;
    for (auto& [p, a] : actors) {
        if (now - a.lastSeen > 650 && !a.injury.wake && !a.injury.bleedUntil) continue;
        if (a.yielded && now - a.lastAim > 3500) a.yielded = false;
        if (p != target && now < a.nextHealthCheck && !a.postKnockoutHealth &&
            !(a.injury.bleedUntil && now >= a.injury.bleedUntil)) continue;
        a.nextHealthCheck = now + 130;
        if (!exists(p)) continue;
        if ((a.isolated || (a.injury.arm && s.arms)) && !a.injury.wake && living(p) &&
            PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(p, FALSE) && PED::IS_PED_ON_FOOT(p))
            TASK::TASK_FLEE_PED(p, player, 0, 0);
        if (!s.injuries) continue;
        const bool bleeding = a.injury.bleedUntil != 0;
        if (a.injury.hurt() && living(p)) updateInjury(player, p, a, now, s);
        if (bleeding) continue;
        const auto hp = ENTITY::GET_ENTITY_HEALTH(p);
        if (hp < a.health && a.health > 0 && !a.injury.wake &&
            ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED(p) && !PED::IS_PED_IN_MELEE_COMBAT(p)) {
            Hash weapon = 0;
            if (a.impactAt && now - a.impactAt <= 400) {
                weapon = a.impactWeapon;
                a.impactAt = 0;
            } else if (lastFire && now - lastFire <= 350 &&
                       ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, player, FALSE, FALSE)) {
                weapon = lastGun;
            } else if (hp <= 0 && PED::GET_PED_SOURCE_OF_DEATH(p) == player) {
                const Hash cause = PED::GET_PED_CAUSE_OF_DEATH(p);
                if (cause && WEAPON::IS_WEAPON_VALID(cause)) weapon = cause;
            }
            wound(player, p, a, hp, s, now, weapon);
            a.health = ENTITY::GET_ENTITY_HEALTH(p);
        } else a.health = hp;
    }
    if (s.intimidation && target.valid() && living(target) && WEAPON::IS_PED_ARMED(player, 6)) {
        const float meters = s.distanceCm / 100.f;
        if (distance2(pos(player), pos(target)) <= meters * meters)
            confront(player, target, actors.at(target), actors, now, s);
    }
    if (s.witnesses || s.radio || s.cars || s.sounds || s.intervene)
        law.update(player, target, actors, now, s, fired);
    if (now >= nextCleanup) {
        std::erase_if(actors, [&](const auto& entry) {
            const Actor& a = entry.second;
            if (!exists(entry.first)) return true;
            if (ENTITY::IS_ENTITY_DEAD(entry.first)) return a.health <= 0 || now - a.lastSeen > 650;
            return !a.injury.hurt() && !a.yielded && !a.isolated && now - a.lastSeen > 15000;
        });
        nextCleanup = now + 1500;
    }
}

void script() {
    if (getGameVersion() != 1794606036 || !nativeExists(0x8173B594DC070A03ull) ||
        !nativeExists(0x42615B6328A69F09ull) || !nativeExists(0xC6E004E4798B2EC7ull)) {
        showNotification("GTA VI Realism requires Xbox Series 1.0.2.1.");
        return;
    }
    readSettings();
    if (settings.shotgun && !limbs::connect(reinterpret_cast<uintptr_t>(getGameBase())))
        logLine("GTA VI Realism: unsupported limb effect layout. Shotgun effects disabled.");
    keyboardHandlerRegister(onKey);
    showNotification("GTA VI Realism 0.2  /  Made By Rofus");
    uint32_t previous = static_cast<uint32_t>(MISC::GET_GAME_TIMER());
    Time now = 1;
    for (;;) {
        const auto game = static_cast<uint32_t>(MISC::GET_GAME_TIMER());
        now += std::min(game - previous, 500u);
        previous = game;
        const auto player = PLAYER::PLAYER_PED_ID();
        const bool ready = !DLC::GET_IS_LOADING_SCREEN_ACTIVE() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()
            && living(player) && protagonist(player);
        if (!ready || player != active) {
            if (active.valid()) reset();
            freeRoam = false;
            nextFlow = 0;
            if (ready) active = player;
        }
        if (ready && now >= nextFlow) {
            VhFlow flow{};
            if (getFlowState(&flow)) freeRoam = flow.running && flow.ticking && !flow.busy;
            nextFlow = now + 1300;
        }
        if (ready && freeRoam && CAM::IS_SCREEN_FADED_IN() && CAM::IS_GAMEPLAY_CAM_RENDERING())
            update(player, now);
        else {
            law.reset();
            if (power.enabled()) power.stop();
            toggleRequested = false;
        }
        scriptWait(0);
    }
}
}
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        scriptRegister(module, realism::script);
        unloadHandlerRegister(module, realism::reset);
    } else if (reason == DLL_PROCESS_DETACH && !reserved) {
        keyboardHandlerUnregister(realism::onKey);
        scriptUnregister(module);
    }
    return TRUE;
}
