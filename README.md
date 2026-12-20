# GTA VI Realism

<sub>Made By Rofus</sub>

**[Download GTA VI Realism for Windows](https://github.com/rofus694-ui/GTA-VI-Realism/raw/main/download/GTA-VI-Realism.zip)** · Alpha 0.2 · Story Mode free roam

GTA VI Realism changes how nearby witnesses, officers and injured NPCs react. Use the Windows configurator to choose features and tune the timing and probabilities.

This alpha targets **Xbox Series 1.0.2.1 in VODKA on Windows x64**. The build, installer and simulated gameplay tests have passed. Live game behavior and frame times still need testing.

## Install

1. Close the game and extract the [download ZIP](https://github.com/rofus694-ui/GTA-VI-Realism/raw/main/download/GTA-VI-Realism.zip).
2. Open **RealismConfigurator.exe**. Check the detected folder against **VODKA → Mods → Open folder**. Use **Change folder** if needed.
3. Pick your settings and click **Install mod**. For an existing installation, use **Save changes** in the new configurator to update. Start Story Mode and look for the GTA VI Realism 0.2 notification.

The app installs `GTAVIRealism.asi` and `GTAVIRealism.ini`. It includes ViceHook 0.10.1 and keeps an existing copy if present. If you also use Simple Menu, switch off No Cops and Dumber Cops while testing reports.

Reopen the app with the game closed to change settings or **Uninstall**. Uninstall removes this plugin and keeps the shared loader and your preferences.

![Windows configurator showing the Superhero controls](configurator.png)

## Superhero

Press **F2** in free roam to freeze nearby NPCs and their vehicles. Your player moves at normal speed. A punch briefly releases its target before the freeze resumes. Tap the left mouse button or right trigger with a gun equipped on foot to launch one visible round at **1 meter per second**. Five meters takes about five seconds.

Press the key again to release the scene and cancel rounds still in flight. Changing characters, loading and leaving gameplay also end the effect. To rebind it, open **Superhero**, click the current key and press F2–F12, a letter or a number. Choose a key you do not use for movement. **Esc** cancels the change.

Superhero uses local movement and position controls. Some animations, ragdolls, projectiles from other characters and distant traffic can keep moving. The slow rounds simulate a straight path and apply a game impact on contact. They use one round of ammo per tap, up to 24 rounds in flight and 100 meters of travel. Switching off cancels the remaining shots.

## What to try

| Setting | Default behavior |
| --- | --- |
| Isolated robberies | A civilian held at gunpoint within 10 m with no other visible witnesses is discouraged from calling while fleeing. A bystander with a view can still report you. |
| Anonymous gunshots | A listener within 65 m can send a nearby available officer on foot to the sound. Reports use location and weapon group. A witness who sees the shooter can identify them normally. |
| Officer radio delay | Each officer gets 5 seconds to report. If all calls are interrupted, the mod tries to prevent a new wanted level. Existing pursuits continue. |
| Vehicle identification | During a chase, if every observing officer dies before reporting, the mod attempts to remove that model from the vehicle description. A completed report protects the model for that chase. |
| Intimidation | Aim within 1 m of a pedestrian, including a cop. Armed NPCs have a 10% chance to keep their normal combat response, rising to 50% in detected groups of four or more. Each encounter rolls once. |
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

The build produces the plugin, runs the rules, dispatch and Superhero simulations, builds the configurator, tests installation in a temporary directory, and verifies `build/GTA-VI-Realism.zip`.

## Credits

The shotgun integration uses game interface research published by [bbc-mods](https://github.com/fxceless/bbc-mods/blob/7bd9aadd38333dccaf5fc6fa9d39ff86602fc47a/mods/chainsaw/src/rva.rs#L1911) and [OverkillVI](https://github.com/WinterMeat/OverkillVI). Camera handling uses [Kerosene's rotation notes](https://kerosene.gg/research/world/camera-freecam-noclip/).

Built with [ViceHook](https://github.com/0x000NULL/vicehook) and the [GTA VI NativeDB](licenses/ViceHook-Notices.md). The police model IDs and identification layout are adapted from [Kerosene](https://github.com/ACDevkit/Kerosene) and [Gamen0ut's vehicle identification research](https://kerosene.gg/research/player/heat/). Bone classification follows the [GTA VI bone tag reference](https://hexm.net/gta6-bones/). Third-party licenses are in [licenses](licenses).
