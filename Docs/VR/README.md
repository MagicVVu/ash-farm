# Ash Farm on Quest 3S

**Using the team's headset?** The APK is installed. Open **App Library → Unknown Sources → Ash Farm** on the headset. You can leave the PC disconnected. See the [first harvest walkthrough](../../README.md#first-harvest) to try the interactions. The build steps below are for developers installing on another device or updating a build.

Standalone Quest and Windows PCVR share the Main map, OpenXR rig, Touch controls, farm simulation and assets. The headset supplies the view and field of view in both modes. The desktop camera's sprint zoom and step motion stay on the monitor.

## Standalone Quest 3S

On first entry to Main, a sunrise marks an eight-second warm-up. The game sets up the basin, tower encounter and station signs, then prepares the ten food and water models. Restarting a season in the same session skips this screen.

![Sunrise and countdown during startup in Main](Arrival.png)

### First launch

After the sunrise, **Touch Controls** opens in front of you. Press **A** to turn the page or **B** to go back. You can also point at a button and squeeze the right trigger. Release the trigger between selections. The seven pages cover movement, supplies, crops, station facilities, weapons, driving and flight.

Squeeze the **right grip** or select **Close** to play. The farm clock and your food and water meters wait while you read the first time. If tracking stops, put the headset back on, release the grips and triggers, and center both sticks. Closing the guide saves your preference on this device. To read it again, holster your gun, squeeze the right grip and choose **Controls** in the backpack.

![First page of the Touch guide in Main with simulated controllers](Controls.png)

Desktop players get a separate [keyboard and mouse guide](Keyboard.png). Scroll to read it, select **Close** to play and choose **Guide** at the bottom of the farm view to reopen it.

Use the standalone APK for routine Quest 3S testing. Launch **Ash Farm** from the headset's app library under **Unknown Sources**. Link and the PC are unnecessary after installation. The app starts directly in VR. If you take off the headset, the game keeps the VR rig and suspends interaction while tracking is unavailable. Release both grips and triggers and centre both sticks when putting it back on.

The standalone build uses mobile multiview, no dynamic shadows and fewer plant meshes per plot. It culls distant districts, parked cars and window detail, and omits the city dust ribbons and decorative surface wear. Crop simulation, collision and pane hit tests use the same rules as on the PC. For a visual check, face the fields and turn toward the south gate, then compare the medical centre and the first city street. Watch for missing ground, vanishing doors or a large frame-time change as you turn.

### Building and updating over USB

Use UE 5.8.4 on Windows with the Android target platform installed, JDK 21, Android SDK platform 36, build tools 36.0.0, NDK 27.2.12479018 and CMake 3.22.1. Point `ANDROID_HOME`, `NDKROOT` and `JAVA_HOME` at those tools. Set `ASHFARM_UE_ROOT` to the engine installation directory containing `Engine`, or pass `-EngineRoot` to the script. Build from a Windows development shell with the editor closed.

1. Connect the developer-enabled Quest via USB, unlock it and allow USB debugging for this PC.
2. From the project root, run `./Tools/VR/PackageQuest.ps1 -Install` in PowerShell. Omit `-Install` for a build only. The script cooks Main and builds the arm64 Vulkan application with ASTC textures into `Saved/Quest`.
3. Check that the package is `com.magicvvu.ashfarm`. Updates use `adb install -r`. Keep the same development signing key. If Android reports a signature mismatch, check which machine signed the existing build before removing anything.
4. With the headset awake, open the game and check both eyes, the cyan pointer, trigger selection, walking and turning. Look for `AshFarm Quest standalone active` in the app log. Repeat after opening the system menu and after headset sleep.

If UnrealPak reports that Zen is healthy but AutomationTool cannot read its log at `[::1]:8558`, check the build shell's proxy settings. When using a proxy, set `HTTP_PROXY` and `HTTPS_PROXY` to that proxy and include `localhost,127.0.0.1,::1,[::1]` in `NO_PROXY` for the build process. This keeps the local Zen connection direct.

## PCVR launch

1. Use this optional mode to test rendering on Windows. The PC runs the game and renders both eyes.
2. Select Meta Horizon Link as the active Windows OpenXR runtime. Open **Link** in the headset's quick controls, connect to the computer over USB Link or Air Link, then select **Launch**. See [Meta's Link guide](https://www.meta.com/help/quest/509273027107091/) and [Epic's OpenXR setup](https://dev.epicgames.com/documentation/unreal-engine/openxr-prerequisites-in-unreal-engine).
3. Run [Play-Quest-PCVR.cmd](../../Play-Quest-PCVR.cmd) from the project root. It checks OpenXR, incrementally builds **AshFarmEditor · Win64 · Development** and opens Main. Use `-BuildOnly` to compile before connecting or `-SkipBuild` for a previously built version. Its rendering overrides apply only to the launched game. In an open editor, use **VR Preview**.
4. Check for `AshFarm PCVR active` in the session log. A regular desktop launch keeps the original farm camera and mouse. The dedicated launcher stops if no runtime manifest is registered. If Unreal opens without a stereo session it retains desktop controls. Use the usual desktop launcher or `-nohmd` to play without VR.

## Touch controls

| Input | Action |
| --- | --- |
| Left stick | Walk in the direction you are looking, up to 1.85 m/s |
| Hold left trigger | Sprint while walking with the stick, up to 4.25 m/s. On the ground in a vehicle, engage nitro. In flight, accelerate forward |
| Left grip | On foot, hold for health, stamina, food, water, medkits and the selected weapon’s ammunition or heat. Release to hide. In a ground vehicle, hold to look back. In flight, squeeze once per gear |
| Right stick left or right | Turn 30° once, then return to neutral |
| X | Board a nearby vehicle or exit when stopped and landed. Leave clearance beside the vehicle |
| Y | Start the jetpack or cut thrust. Cutting thrust in the air causes a fall |
| A / B | Draw the weapon assigned to slot A or B. Press the same button to holster. With food or water in hand, A consumes one and B packs the rest |
| Right grip (side button) | With a firearm drawn, squeeze to raise the sight to the right eye. Squeeze again to lower it. With empty hands, a knife or supplies, toggle the backpack. A squeeze also closes open panels |
| Right trigger | Take food, water or a ripe harvest into the right hand, open a cabinet, interact or select a panel button. Aim away from interactions to fire a drawn weapon. Hold to repeat with the carbine or laser |
| Right stick click | Reload the equipped firearm or vent a warm laser |
| Backpack | Point at A or B to assign any weapon. Select a ration, vegetable or medkit to use one. Select **Build** to spend building materials. |

![Backpack in the Main map at the start of the season](Backpack.png)

The demo pack includes all nine foods, five seed types, water, medical supplies, ammunition, materials and a display trophy. Empty hands rest in a half fist with the wrists angled down from the tracked grips. Turn either controller to roll the corresponding hand.

All five weapons are available immediately. Press A for the carbine (30 loaded, 60 spare) or B for the launcher (1 loaded, 4 spare). Holster first, then assign the Desert Eagle (7 loaded, 21 spare), knife or laser in the backpack. The courtyard armory refills ammunition and medkits. Choosing the same weapon in the opposite slot swaps the two. Slot changes never fire a shot. The depot has a separate stock list. Use **Carrot seed +1** or **Cabbage seed +1** at the depot to replace a depleted starter seed, even when the radio desk is unavailable. Building materials are a shared count and use no depot space.

**Sights and recoil.** Squeeze the right grip with a gun drawn to line up the optic with your right eye. Steer with small wrist movements. Look for a split bar on the carbine, a chevron on the Desert Eagle, a cyan cross on the laser and a range ladder on the launcher. The hands and reticle kick briefly on each shot. The headset view stays steady. A live shot pulses the right controller. The knife has no sight.

**Reloads.** Click the right stick to exchange the carbine or pistol magazine, load a rocket through the rear of the tube or vent a warm laser. At maximum heat the laser vents automatically. Holding the trigger down on the carbine fires through a 30-round magazine and resumes after reloading if spare rounds remain. Release the trigger between pistol or launcher shots.

**Blast radius.** Rockets burst on impact. Sparks spread up to 4.6 m and nearby creatures take less damage farther from the impact. Solid cover blocks the blast. A close hit can injure or down the shooter.

**Fields.** Point at a planted bed and choose **Water**. A new plot needs one bottle at planting and one at half growth. Each of the six established plots needs just the second bottle. Dry plots wait for you. Point at the ripe bed and pull the trigger once to take the harvest directly into your hand.

**Construction.** Choose a turret or shelter, aim at clear, level ground and pull the trigger when the prompt says **Build**. Squeeze the right grip to cancel. Choose **Extend depot** for a storage expansion. Select a field to install a greenhouse.

Point at a nearby item to see the cyan ray and amber dot. A squeeze that picked something up cannot start firing when the item disappears. Release the trigger to attack again. The panel stays in front of the opening position while you look around. Close it to resume stick movement. Recentre both sticks after changing travel modes or losing tracking.

**Driving** — Use the left stick to drive, reverse and steer. Release the trigger and centre the stick to brake. Ground vehicles absorb steps through the suspension while the headset tracks your head directly. Holding the left trigger increases the vehicle's forward speed limit by 70%, reduces steering input to 35% and adds a small vibration at speed. Pull back to override nitro. Release the left grip to return from the rear view. Mounted weapons use the right controller and are disabled while looking back.

**Flight controls** — The jetpack and VTOL start in gear 2. Each squeeze of the left grip advances one gear, wrapping from 5 to 1. The gear briefly appears in view. The left trigger provides forward thrust with the stick centred. Pull back to override it. The right stick controls lift independently. Land the VTOL before exiting. Release the trigger and grip after changing modes or losing tracking to rearm them.

**Jetpack** — Use the left stick to move relative to your gaze and the right stick up or down to climb or descend. Hold down to land and stop the jetpack automatically. Opening the backpack suspends thrust input and holds altitude. Personal weapons and pickups resume on foot.

Near a wall, the panel tries a closer position and then either side. If the space is too narrow, step back and select again. A season result offers **Start new season**. On PCVR, if the stereo session ends for three seconds while the game stays open, control returns to the desktop. To reconnect, start a new Link session and relaunch.

### Greyline base route

1. Walk onto the lighted pad inside the command tower. Squeeze the right trigger, release it and point at **Go to command deck**. Squeeze again. The view fades briefly and keeps your facing direction. Use **Return to lobby** to go back.
2. Visit the east district. Communications has five floors, the residences have three, the medical center has four and the [research center](Research.png) has three. On a pad, the panel shows your current floor and lists the other stops in that building. Use the **right grip** to cancel. Moving off the pad or losing headset tracking before departure cancels the transfer. Return the sticks to center after arrival.
3. On the medical center's ground floor, step off the pad and approach Joy at reception. Squeeze the trigger to talk or select **Treatment**. Care restores health without taking a medkit. Finish any reload first. Close the panel before walking away.
4. All six fields start planted. Select a crop to inspect growth, water it and harvest when ripe. Stocking produce does not unlock research seeds. An empty plot accepts carrot or cabbage, or use **Lab seeds** for potato, corn and beet.
5. To recover a seed line, point at the sample cache, select **Collect sample**, then take it to the intake at the lab south of the fields. Register it and use the analyzer inside. Allow three free storage slots. If the seed supply reaches zero, return to the analyzer to replace one seed.

The lift signs and Joy's trigger prompt are local to the VR session. Regular desktop play continues to use **E** and the desktop menus.

Main PIE previews with a simulated controller and a flat camera

| Left grip on foot | Assigning the Desert Eagle to a slot |
|---|---|
| ![Health and ammunition at a glance](Vitals.png) | ![Five available weapons](Weapons.png) |

| Desert Eagle sight | Changing the carbine magazine |
|---|---|
| ![A chevron marks the aiming point](DesertEagleSight.png) | ![Left hand pulling the magazine free](RifleReload.png) |

| Rocket impact at close range | Climbing into Truck 06 |
|---|---|
| ![Sparks spreading from the impact](Blast.png) | ![Reaching for the grab rail](Board.png) |

| Driving toward the south gate | Holding the left grip | Shifting the jetpack to fifth gear |
|---|---|---|
| ![Truck cab](TravelCab.png) | ![Rear view toward the farm](TravelRear.png) | ![Flight gear readout](TravelGear5.png) |

| Joy at reception | Replanting with recovered seeds |
|---|---|
| ![Treatment restores health at the counter](Care.png) | ![The lab seed panel after harvesting](ResearchSeeds.png) |

| Pack water and bread at the depot | Use supplies in the field |
|---|---|
| ![Packing supplies from the depot](PackRations.png) | ![Checking pack quantities and recovery values](Rations.png) |

### First field test

- Face the well by the water treatment building. Select it, press **Pump water**, and check that the reserve rises only once per squeeze.
- Harvest a ripe bed and pack the crop. Plant a carrot, check seed inventory and water it. The watering count should rise by one and the backpack should lose one bottle. The pump reserve is separate. Fit a greenhouse with three building materials.
- Select the warehouse terminal and choose **Pack rations** to transfer one serving at a time. Close the terminal with the right grip, release and squeeze again to open the field inventory. Use **Eat and drink** when a reserve runs low. Check the counts before and after. Try the residence light switch, then operate the gate from its control box.
- Aim at a nearby city supply and squeeze the trigger. Intact glass blocks the pointer. Fire at the pane, then release and squeeze again to collect the supply. Hold the trigger after pickup and confirm that no shot follows.
- Collect equipment at the armory. Test a shot into cover, a reload and loss of tracking with the trigger held. Hold the left grip while walking and firing, then release it and check that the status panel disappears.
- Check both eyes in the headset and record CPU, render and GPU frame times at the well, in a city street and at the south gate at midnight. For 72 Hz the frame budget is 13.89 ms, for 90 Hz it is 11.11 ms.

## Scope

The current interaction uses pointing and world-space controls. Physical object manipulation, manual magazine insertion and the complete management interface remain outside the current Touch controls. The APK is only needed for standalone play.

The controller reads UE 5.8's native OpenXR Touch keys. The project creates its desktop Enhanced Input context at runtime. If a global Enhanced Input default mapping context is introduced, migrate and retest the OpenXR actions at session creation. The native fallback depends on the engine's legacy XR action registration.

## Verification

The [hand and weapon integration run](HandChecks.json) passed 909 checks across 12 Main suites on UE 5.8.4. The images above use a flat editor camera and simulated Touch poses. The audio suite checks mixer events with speaker output muted.

On a Quest 3S updated over USB, the first launch during sleep timed out. A cold start with the headset awake reached Main and logged `AshFarm Quest standalone active` and `Touch controls enabled on this player`. A short sample showed 20–37 FPS at a 72 Hz display setting. The device log also contains UV channel warnings seen in the previous build. Check physical vibration strength, binocular alignment and comfort while wearing the headset.

Run `AshFarm.VR` for component lifecycle, snap turn, movement, tracking loss, weapon pose and station access checks. Run `AshFarm.` for the wider UE automation suite.

To repeat the Main checks, set `ASHFARM_INTEGRATION_SUITES=VRHands,VRTravel,VRStations,VRPanel,Ledger,SeedLab,Gate,Sanctuary,Arsenal,Traversal,Flight,MotorPool,Rover,VehicleFire`. Start a dedicated Development Editor with `-FarmVRProbe`, open Main in a flat viewport with PIE stopped, then run [verify_main.py](../../Tools/Integration/verify_main.py). The runner creates a new PIE world for each suite. Check `Saved/Integration/checks.json` and the individual reports or set `ASHFARM_INTEGRATION_OUTPUT` to choose another folder.

- [VRHands](../../Tools/VR/verify_hands.py) checks the desktop guide, then uses simulated Touch poses to check the first launch, focus loss, page navigation, closing and reopening from the backpack. It also checks the idle pose, status panel, four sights and reloads, rocket splash, eating, drinking and truck transitions. The probe leaves the player's read preferences untouched.
- [VRTravel](../../Tools/VR/verify_travel.py) simulates boarding the truck, switching to the rear view and returning to the cab, using nitro with a centred stick, braking, exiting and cycling through all five jetpack gears.
- [VRStations](../../Tools/VR/verify_stations.py) uses a simulated aim pose, the game's collision traces and the actual world-space widget. It moves the test character between sites and advances a test crop. It checks all 17 landings, cancellation, treatment and seed recovery through replanting. The probe only runs in an editor PIE session with the explicit command-line flag and refuses to run in stereo.
- [VRPanel](../../Tools/VR/verify_panel.py) checks the panel layouts on a flat viewport. With `-FarmVRProbe`, it also packs and consumes water and food. [Sanctuary](../../Tools/Farmstead/verify_sanctuary.py) exercises the keyboard routes, clinic and six fields.

The [integration report](../NightWatch/Robot.json) covers the patrol robot, supplies and the expanded base. VR checks used a simulated controller in a flat viewport.

Earlier PCVR milestone on UE 5.8.3, Win64 Development Editor

| Pass | Result | Local evidence |
|---|---|---|
| Editor build | Passed | `Saved/Logs/QuestBuild.log` |
| UE automation with HMD disabled | 63 passed | `Saved/Logs/QuestAutomation.log` |
| Desktop Main PIE, eight suites | 503 checks passed | `Saved/QuestCurrent/checks.json` |
| Panel layout on a flat viewport | Six screens, 17 checks passed | `Saved/QuestCurrent/VRPanel/main-pie.json` |
| Final station run with simulated controller aim | 59 checks passed | `Saved/QuestStations/main-pie.json` |

Rendered tests used DX12 with ray tracing and virtual shadow maps disabled for the test process, as in the PCVR launcher. The final station run supersedes the earlier VRStations entry in the combined report. The Windows test environment did not have an active OpenXR runtime. Headset tracking, comfort, Touch bindings, physical pointer alignment, Link disconnect recovery and stereo frame times still need a Quest 3S session.
