# GTA VI Realism

<sub>Made By Rofus</sub>

**[Download GTA VI Realism for Windows](https://github.com/rofus694-ui/GTA-VI-Realism/raw/main/download/GTA-VI-Realism.zip)** · Alpha 0.9 · Story Mode free roam

GTA VI Realism changes how nearby witnesses, officers and injured NPCs react. Use the Windows configurator to choose features and tune the timing and probabilities.

This alpha targets **Xbox Series 1.0.2.1 in VODKA on Windows x64**. The build, installer and simulated gameplay tests have passed. Live game behavior and frame times still need testing.

## Install

1. Close the game and extract the [download ZIP](https://github.com/rofus694-ui/GTA-VI-Realism/raw/main/download/GTA-VI-Realism.zip).
2. Open **RealismConfigurator.exe**. Check the detected folder against **VODKA → Mods → Open folder**. Use **Change folder** if needed.
3. Pick your settings and click **Install mod**. For an existing installation, use **Save changes** in the new configurator to update. Start Story Mode and look for the GTA VI Realism 0.9 notification.

The app installs `GTAVIRealism.asi` and `GTAVIRealism.ini`. It includes ViceHook 0.10.1 and keeps an existing copy if present. If you also use Simple Menu, switch off No Cops and Dumber Cops while testing reports.

Reopen the app with the game closed to change settings or **Uninstall**. Uninstall removes this plugin and keeps the shared loader and your preferences.

To check a recurring hitch, click **Disable all**, then **Save changes** and start the game. With every feature off, Realism exits before running gameplay checks or registering a hotkey. You should see `all features off` in `mods\ViceHook.log` and no Realism startup notification. Other mods still run. Reopen this version of the configurator when you want to enable features again. Saving from an older app reinstalls that older plugin.

![Windows configurator showing the Superhero controls](configurator.png)

## What's new in 0.9

- **Backward crawl** uses GTA VI's own downed leg movements. When both sides are injured, the mod checks playback again after waking, an interrupted animation or a get-up attempt. It never teleports the NPC. The exact pose and how far the NPC moves depend on the clip, character and surroundings.
- **Neck wounds** use different clips for standing and grounded NPCs. The mod leaves a fall in progress alone and temporarily blocks ordinary ambient reactions such as surrender. Starting a clip late never extends the five-second timer.
- No changes to `anim.rpf` or the base game are needed.

- A nonfatal leg or foot hit and injuries to both arms now lead to a **ten-second blackout** after five seconds of distress. Extra hits during a blackout still do damage without extending the timer. F6 shows the countdown and whether a blackout is pending. The old `Unconscious` value is ignored.
- The mod no longer raises minimum injury severity, stretches the game's bleed-out time to an hour, disables incoming damage or resets a survivor's health on wake-up. A lethal follow-up on a recovering NPC stays lethal.
- **Superhero** can switch to 20% world speed with movement assistance on foot if the game rejects the usual player speed correction.
- **F6** toggles the injury display. Use **F7** if Superhero already uses F6. This works in Story Mode free roam with **Persistent injuries** enabled. Aim at an NPC or leave the display on to follow the most recent injury.
- **Legs** shows which sides the mod recorded, including foot hits. Look for **Legs Both** and **Backward crawl / playing** after wake-up. **Checking backward crawl** means loading or playback confirmation is pending. **Ground physics** is the fallback. The game may still override an injury task.
- **Neck / standing clip playing** and **Neck / ground clip playing** mean the game confirmed the selected animation. The overlay can also show hand targeting or physics if the game declines the clip.
- **Hand in place** means at least one hand was measured within 13 cm of the requested target. The game can override the pose. **Unconfirmed** means the game has not shown the mod a matching hand position.
- If the console key is difficult to find, [ViceHook supports rebinding it](https://github.com/0x000NULL/vicehook/blob/main/docs/INSTALL.md#vicehookini). With the game closed, set `console_key=F8` in the `[keys]` section of `ViceHook.ini` beside `ViceHook.dll`. The shared installer leaves ViceHook's settings alone.

## Police and robberies

- **Robbery handovers** now stay under the game's control. The mod stops sending hands-up commands to ordinary robbery targets. Changing targets releases the previous weapon restriction. Nearby people can still panic or run.
- **Officer self-defense** is on by default for new installs. It also turns on when updating with witnesses or radio enabled. A nearby officer with a clear view can engage immediately if you aim at them, they see you fire with a weapon drawn, or you are wanted with a weapon out. The five-second timer still applies to backup. Actual firing depends on line of sight, the officer's weapon and the game AI.
- **First critical hit** under **Injuries** controls the chance of a blackout. The default is **35%**. This chance applies to an initial critical torso or single-arm hit. Legs, feet and both arms always trigger the reaction if the NPC survives. Subsequent critical hits after that reaction can still knock the person out. Head and neck rules are separate.

## Store robbery questions

Turn on **Police & witnesses → Store robbery questions**. During a search following an indoor hold-up, holster your weapon, stay on foot within 35 m of the scene and let an officer approach. Watch for **Did you see anyone run away?** You have up to 10 game seconds to answer.

- Press **←** or **→** to send the officer toward your character's left or right. Face the direction you want before you answer. An available partner can follow.
- The prompt needs an officer on foot with a clear view within 14 m. It expires if you leave, draw a weapon, fire again or the officers engage you. The reply never clears your stars.
- This is a subtitled simulation. The plugin checks for an indoor civilian held at gunpoint, an active wanted level and signs of identification or combat. It cannot verify the star color, the exact store event or the cameras. Another indoor hold-up may also qualify. The game's police AI and navigation can override the directions.

## Injury reactions

Injury timers follow active play time, including in slow motion. The plugin reacts on the first available gameplay frame at or after each deadline. Police timers still use the game's clock.

| Situation | Reaction |
| --- | --- |
| Light hit | About 2.5 seconds on the ground, then an injured walk. Repeated hits worsen the gait. Each hit from the fourth onward has a 35% chance to start a 12-second bleed-out. |
| Critical hit | Five seconds of panic and pain cries. When a blackout is due, nearby NPCs get a short warning subtitle. Blackouts last ten seconds. |
| Legs and feet | One injured side keeps the limp. Two injured sides use a backward movement while awake. If a clip is interrupted, the mod can retry or try another clip. When playback fails it checks for standing or walking and requests a physics reaction. Some NPCs may lie still. |
| Hands and arms | Injuries persist after waking. The other hand tries to support the wrist. For a forearm or elbow injury, the injured arm folds across the waist and the other hand supports the elbow. This takes priority over a wrist injury. The mod also restricts weapons and calls and interrupts climbs, vaults and ladder use. |
| Neck | On a detected player neck shot, the plugin tries to delay the initial fatal reaction for five seconds. Further damage may end it sooner. It requests the game's neck injury animation, plays pain cries and adds a synthesized gasp within 12 m. If standing playback fails, the mod tries to place the NPC's hands near the neck. **Pain sounds** controls both effects. The gasp uses Windows audio. |

## Superhero

Press **F2** in free roam to slow the world to **5% speed**. NPC animations and physics, including reactions to punches and gunshots, follow the game clock. The plugin measures the distance you cover in real time and adjusts your character's ground movement while walking, running or sprinting. The correction takes a few steps to settle. If the override is unavailable or too slow at maximum rate, **Movement assist** switches to 20% world speed and uses small horizontal pushes while you are already moving on the ground. It stops applying force when you stop moving or leave the ground. Jumping, climbing, swimming and riding in vehicles are outside its scope.

Use your usual fire button, including holding it for automatic weapons. The game handles firing, ammunition, projectiles and impacts. Some weapon cooldowns, paired melee animations and reloads may still follow world time. For a speed check, run straight on open ground for a few seconds. Look for the Superhero movement reading in `mods\ViceHook.log`.

Press the key again to resume. Changing characters, loading and leaving gameplay also end the effect. Turn off Focus and other game speed mods before using Superhero. If the timing checks fail, Superhero stays off. To rebind it, open **Superhero**, click the current key and press F2–F12, a letter or a number. **Esc** cancels the change.

## Performance

The plugin skips nearby NPC checks when no feature needs them. With only Superhero enabled, it waits for the hotkey before checking the game. With gameplay features active, it locates the story controller once and checks its mission flags directly. Loading a new scene or losing the controller can trigger another lookup. If the check fails, the features pause.

## What to try

| Setting | Default behavior |
| --- | --- |
| Isolated robberies | A civilian held at gunpoint within 10 m with no other visible witnesses is discouraged from calling while fleeing. A bystander with a view can still report you. |
| Anonymous gunshots | Each person within 65 m who hears gunfire without seeing the shooter has a 50% chance to report the location and weapon group. A gap of more than 400 ms starts a new burst. A report can send an available officer on foot to investigate. Eyewitnesses still identify the shooter normally. |
| Officer radio delay | Each officer gets 5 seconds to report. If all calls are interrupted, the mod tries to prevent a new wanted level. Existing pursuits continue. |
| Vehicle identification | During a chase, if every observing officer dies before reporting, the mod attempts to remove that model from the vehicle description. A completed report protects the model for that chase. |
| Intimidation | Aim within 1 m of an armed civilian. They have a 10% chance to keep their normal combat response, rising to 50% in detected groups of four or more. Officers use their own threat response. |
| After a knockout | With injuries and intimidation on, aim directly at a recovered civilian on foot to make them raise their hands or cower. This works beyond the usual close range. Lower your gun and they can flee with the same injuries. |
| Persistent injuries | A detected head hit has a 70% fatality target. Survivors get a ten-second blackout. Waking retains limb injuries for the life of the tracked NPC. |
| Shotgun limb loss | A player shotgun hit can trigger the game's own limb effect on the struck part. A fresh leg hit after an NPC dies can also trigger it if the game records the player and bone. The game controls the timing of the wound textures and particles. |
| Police intervention | Off by default. An officer who sees an NPC attack you first can engage the attacker when you have no wanted level. |

## Alpha limits

- The game exposes nearby characters and line of sight. The mod infers a robbery from close armed targeting and simulates reporting with temporary wanted suppression. Native dispatch, late phone calls, scripted crimes and bystanders outside the nearby list can override this. Anonymous reports direct an existing patrol when available.
- Vehicle sightings use estimated sight lines and the vehicle model. The game can keep multiple records or rebuild them. Identification from before the plugin started may be indistinguishable from a new sighting.
- Injury detection samples health changes and bone tags. Health loss and knockout state approximate white and yellow markers. Several hits in one sample can merge. Some instant kills are irreversible, especially before the mod sees the NPC. The game can override hand poses and ground movement. A climb can start before the mod interrupts it. Switching characters or reloading the plugin resets tracked NPCs.

### Quick check in Story Mode

1. Hold up an unarmed pedestrian and request money. Then switch to another pedestrian. Check that the normal interaction can finish without repeated hands-up restarts.
2. With **Officer self-defense** on, compare a holstered weapon with directly targeting an officer who can see you. Test with Simple Menu's police overrides off.
3. Try hits on opposite feet of the same NPC, then watch beyond 60 seconds and through recovery. Press F6 to monitor the detected sides and playback. Compare a neck reaction while standing with one on the ground. In `mods\ViceHook.log`, look for `both leg sides recorded`, `backward crawl playback confirmed` and `neck animation playback confirmed`. A playback message confirms the game started the clip. Check F6 for interruptions.

## Build and test

Use Visual Studio 2022 with the x64 C++ tools, the Windows .NET Framework 4.x tools and Python 3. Use the [ViceHook SDK](https://github.com/0x000NULL/vicehook) with its matching runtime. From a Windows command prompt in this checkout, set `VICE_SDK` to the SDK folder containing `inc` and `lib`, and `VICE_RUNTIME` to the full path of `ViceHook.dll`. Run `build.cmd`.

The build produces the plugin, runs the rules, dispatch, Superhero and idle simulations, builds the configurator, tests installation and Disable all in a temporary directory, and verifies `build/GTA-VI-Realism.zip`.

To check the timer layout against a local copy of the supported build, run `build\power.exe "path\to\game_scarlett_master.exe"`. This optional test maps the file read-only without executing it. In free roam, check single shots and automatic fire, punch reactions, movement on foot and a second key press to restore normal speed.

## Credits

The cached mission check uses the controller and runner layout documented in [ViceHook's story flow source](https://github.com/0x000NULL/vicehook/blob/01ab183/src/flow.cpp).

Animation names and IDs were checked against the [GTA VI Native DB clip catalogue](https://github.com/OnlyMoisties/gta6-native-db/blob/main/names/anims.tsv) and the [GTA VI dictionary list](https://github.com/DurtyFree/gta-vi-data-dumps/blob/main/animDicts.json). The [VISE animation player](https://github.com/letilav0/VISE/blob/main/plugins/vise-menu/src/trainer.cpp) and its [playback checks](https://github.com/letilav0/VISE/blob/main/plugins/vise-menu/src/anim_player.hpp) informed the primary task check and streaming timeouts. The [VISE animation layout notes](https://github.com/letilav0/VISE/blob/main/docs/re-deep/ped-flags-anims-tasks-1.0.2.1.md) and [ragdoll tests](https://github.com/letilav0/VISE/blob/main/docs/re-deep/outfits-and-peds-tasks-1.0.2.1.md) informed the task requests. [Ped Damage Overhaul for RDR2](https://github.com/HJHughJanus/PedDamageOverhaulRDR2) was another reference for leg injury reactions.

Ground reactions use the injury controls documented in [OverkillVI](https://github.com/WinterMeat/OverkillVI/blob/main/overkill_core.hpp). Arm poses use inverse kinematics with [the SET_IK_TARGET interface](https://gta6.gg/natives/0x903113263CD8863E/) and experimental [arm indices](https://cfxnatives.dev/natives/SET_IK_TARGET). The warning and interview lines are subtitles without recorded dialogue.

Hand and elbow poses and the fallback neck gesture use procedural hand targets. The ZIP contains no third-party animation files or reference clips.

The shotgun integration uses game interface research published by [bbc-mods](https://github.com/fxceless/bbc-mods/blob/7bd9aadd38333dccaf5fc6fa9d39ff86602fc47a/mods/chainsaw/src/rva.rs#L1911) and [OverkillVI](https://github.com/WinterMeat/OverkillVI). [OverkillVI's timer notes](https://github.com/WinterMeat/OverkillVI/blob/main/overkill_core.hpp) informed the minimum time step check. [QuicksilverVI](https://github.com/ApolloVulpez/QuicksilverVI) inspired the 5% speed target. The [Kerosene movement tests](https://github.com/ACDevkit/Kerosene/blob/main/src/player.cpp) informed the grounded movement fallback.

Built with [ViceHook](https://github.com/0x000NULL/vicehook) and the [GTA VI NativeDB](licenses/ViceHook-Notices.md). The police model IDs and identification layout are adapted from [Kerosene](https://github.com/ACDevkit/Kerosene) and [Gamen0ut's vehicle identification research](https://kerosene.gg/research/player/heat/). Bone classification follows the [GTA VI bone tag reference](https://hexm.net/gta6-bones/). Third-party licenses are in [licenses](licenses).
