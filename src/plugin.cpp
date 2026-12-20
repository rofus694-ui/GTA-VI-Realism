#include "law.hpp"

#include <string>

namespace realism {
namespace {
Settings settings;
Actors actors;
Law law;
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
    settings.delay = get(L"Delay", 5, 1, 15);
    settings.hearing = get(L"Hearing", 65, 10, 120);
    settings.distanceCm = get(L"DistanceCm", 100, 50, 500);
    settings.alone = get(L"Alone", 10, 0, 100);
    settings.group = get(L"Group", 50, 0, 100);
    settings.fatality = get(L"Fatality", 70, 0, 100);
    settings.unconscious = get(L"Unconscious", 30, 5, 120);
}

void reset() {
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
    const bool fired = PED::IS_PED_SHOOTING(player) != FALSE;
    const Ped target = targetPed();
    if (target.valid()) observe(target, now);
    if (now >= nextNearby) {
        std::array<Ped,512> list{};
        const auto count = nearby(player, list);
        for (size_t i = 0; i < count; ++i) {
            if (list[i] != player && list[i].valid()) observe(list[i], now);
        }
        nextNearby = now + (target.valid() || fired ? 170 : 350);
    }

    for (auto& [p, a] : actors) {
        if (now - a.lastSeen > 650 && !a.injury.wake) continue;
        if (a.yielded && now - a.lastAim > 3500) a.yielded = false;
        if (p != target && now < a.nextHealthCheck && !a.postKnockoutHealth) continue;
        a.nextHealthCheck = now + 130;
        if (!exists(p)) continue;
        if ((a.isolated || (a.injury.arm && s.arms)) && !a.injury.wake && living(p) &&
            PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(p, FALSE) && PED::IS_PED_ON_FOOT(p))
            TASK::TASK_FLEE_PED(p, player, 0, 0);
        if (!s.injuries) continue;
        if (a.injury.hurt() && living(p)) updateInjury(player, p, a, now, s);
        const auto hp = ENTITY::GET_ENTITY_HEALTH(p);
        if (hp < a.health && a.health > 0 && !a.injury.wake &&
            ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED(p) && !PED::IS_PED_IN_MELEE_COMBAT(p)) {
            wound(p, a, hp, s, now);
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
            if (!living(entry.first)) return true;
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
    showNotification("GTA VI Realism 0.1  /  Made By Rofus");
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
        else law.reset();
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
        scriptUnregister(module);
    }
    return TRUE;
}
