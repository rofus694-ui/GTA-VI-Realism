# GTA VI Realism

<sub>Made By Rofus</sub>

**[Download GTA VI Realism for Windows](https://github.com/rofus694-ui/GTA-VI-Realism/raw/main/download/GTA-VI-Realism.zip)** · Alpha 0.4 · Story Mode free roam

GTA VI Realism changes how nearby witnesses, officers and injured NPCs react. Use the Windows configurator to choose features and tune the timing and probabilities.

This alpha targets **Xbox Series 1.0.2.1 in VODKA on Windows x64**. The build, installer and simulated gameplay tests have passed. Live game behavior and frame times still need testing.

## Install

1. Close the game and extract the [download ZIP](https://github.com/rofus694-ui/GTA-VI-Realism/raw/main/download/GTA-VI-Realism.zip).
2. Open **RealismConfigurator.exe**. Check the detected folder against **VODKA → Mods → Open folder**. Use **Change folder** if needed.
3. Pick your settings and click **Install mod**. For an existing installation, use **Save changes** in the new configurator to update. Start Story Mode and look for the GTA VI Realism 0.4 notification.

The app installs `GTAVIRealism.asi` and `GTAVIRealism.ini`. It includes ViceHook 0.10.1 and keeps an existing copy if present. If you also use Simple Menu, switch off No Cops and Dumber Cops while testing reports.

Reopen the app with the game closed to change settings or **Uninstall**. Uninstall removes this plugin and keeps the shared loader and your preferences.

To check a recurring hitch, click **Disable all**, then **Save changes** and start the game. With every feature off, Realism exits before running gameplay checks or registering a hotkey. You should see `all features off` in `mods\ViceHook.log` and no Realism startup notification. Other mods still run. Reopen this version of the configurator when you want to enable features again. Saving from an older app reinstalls that older plugin.

![Windows configurator showing the Superhero controls](configurator.png)

## Superhero

Press **F2** in free roam to slow the world to **5% speed**. NPC animations and physics, including reactions to punches and gunshots, follow the game clock. Version 0.4 measures the distance you cover in real time and adjusts your character's ground movement while walking, running or sprinting. The correction takes a few steps to settle. Jumping, climbing, swimming and riding in vehicles are outside its scope.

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
| Intimidation | Aim within 1 m of a pedestrian, including a cop. Armed NPCs have a 10% chance to keep their normal combat response, rising to 50% in detected groups of four or more. Each encounter rolls once. |
| After a knockout | With injuries and intimidation on, aim directly at a recovered NPC on foot to make them raise their hands or cower. This works beyond the usual close range. Lower your gun and they can flee with the same injuries. |
| Persistent injuries | A detected head hit has a 70% fatality target. Survivors and critical limb injuries get a 30-second knockout. Waking retains limb injuries for the life of the tracked NPC. |
| Shotgun limb loss | Player shotgun hits request the game's own limb effect for the struck section of an arm or leg. The build and game routines are checked before use. |
| Neck wounds | Recognized player gunshots to the neck trigger distress and a 10-second health drain. The reaction uses pain sounds and ducking to approximate choking. Other damage may end it sooner. |
| Leg and arm reactions | One injured leg slows movement. Two slow it further. An arm injury restricts weapon switching and calls. NPCs can still flee and cry out. |
| Police intervention | Off by default. An officer who sees an NPC attack you first can engage the attacker when you have no wanted level. |

## Alpha limits

- The game exposes nearby characters and line of sight. The mod infers a robbery from close armed targeting and simulates reporting with temporary wanted suppression. Native dispatch, late phone calls, scripted crimes and bystanders outside the nearby list can override this. Anonymous reports direct an existing patrol when available.
- Vehicle sightings use estimated sight lines and the vehicle model. The game can keep multiple records or rebuild them. Identification from before the plugin started may be indistinguishable from a new sighting.
- Injury detection samples health changes and bone tags. Health loss and knockout state approximate yellow damage zones. Instant kills may be irreversible. Injured movement uses speed and posture changes. Exact hopping and crawling animations are still experimental goals. Switching characters or reloading the plugin resets tracked NPCs.

## Build and test

Use Visual Studio 2022 with the x64 C++ tools, the Windows .NET Framework 4.x tools and Python 3. Use the [ViceHook SDK](https://github.com/0x000NULL/vicehook) with its matching runtime. From a Windows command prompt in this checkout, set `VICE_SDK` to the SDK folder containing `inc` and `lib`, and `VICE_RUNTIME` to the full path of `ViceHook.dll`. Run `build.cmd`.

The build produces the plugin, runs the rules, dispatch, Superhero and idle simulations, builds the configurator, tests installation and Disable all in a temporary directory, and verifies `build/GTA-VI-Realism.zip`.

To check the timer layout against a local copy of the supported build, run `build\power.exe "path\to\game_scarlett_master.exe"`. This optional test maps the file read-only without executing it. In free roam, check single shots and automatic fire, punch reactions, movement on foot and a second key press to restore normal speed.

## Credits

The cached mission check uses the controller and runner layout documented in [ViceHook's story flow source](https://github.com/0x000NULL/vicehook/blob/01ab183/src/flow.cpp).

The shotgun integration uses game interface research published by [bbc-mods](https://github.com/fxceless/bbc-mods/blob/7bd9aadd38333dccaf5fc6fa9d39ff86602fc47a/mods/chainsaw/src/rva.rs#L1911) and [OverkillVI](https://github.com/WinterMeat/OverkillVI). [OverkillVI's timer notes](https://github.com/WinterMeat/OverkillVI/blob/main/overkill_core.hpp) informed the minimum time step check. [QuicksilverVI](https://github.com/ApolloVulpez/QuicksilverVI) inspired the 5% speed target.

Built with [ViceHook](https://github.com/0x000NULL/vicehook) and the [GTA VI NativeDB](licenses/ViceHook-Notices.md). The police model IDs and identification layout are adapted from [Kerosene](https://github.com/ACDevkit/Kerosene) and [Gamen0ut's vehicle identification research](https://kerosene.gg/research/player/heat/). Bone classification follows the [GTA VI bone tag reference](https://hexm.net/gta6-bones/). Third-party licenses are in [licenses](licenses).
