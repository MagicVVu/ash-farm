# Ash Farm on Quest 3S

This first PCVR pass runs the Windows project on a PC. It uses Unreal's OpenXR plugin, two tracked Touch controllers and the original Main map. The desktop launcher, default view, bindings and project-wide rendering settings stay in place.

## Launch

1. Build **AshFarmEditor · Win64 · Development** for UE 5.8. The local development build uses 5.8.3.
2. Connect Quest 3S over USB Link and select Meta Horizon Link as the active OpenXR runtime in Windows. Enter Link in the headset before starting Unreal. See [Meta's Link guide](https://developers.meta.com/vr/documentation/unreal/unreal-link/) and [Epic's OpenXR setup](https://dev.epicgames.com/documentation/unreal-engine/openxr-prerequisites-in-unreal-engine).
3. Run [Play-Quest-PCVR.cmd](../../Play-Quest-PCVR.cmd) from the project root, or open Main and choose **VR Preview**. The launcher finds the engine via Epic's manifest or `ASHFARM_UE_ROOT` and checks the Windows runtime. Its ray tracing and shadow overrides last one process. A Win64 game can also request stereo with `-vr`.
4. Check for `AshFarm PCVR active` in the session log. A regular desktop launch keeps the original farm camera and mouse. The dedicated launcher stops if no runtime manifest is registered. If Unreal opens without a stereo session it retains desktop controls. Use the usual desktop launcher or `-nohmd` to play without VR.

## Touch controls

| Input | Action |
| --- | --- |
| Left stick | Walk in the direction you are looking, up to 1.85 m/s |
| Right stick left or right | Turn 30° once, then return to neutral |
| Right trigger with open hand | Point to select an object or press a panel button. On a lift pad or at reception, squeeze once to open the local controls |
| A / B | Toggle the inventory panel / close any open panel |
| Hold right grip, then squeeze trigger | Aim with the right controller and attack. Release grip to point again |
| X / Y | Cycle owned weapons / reload |
| Field inventory | Check health, food, water and stamina. Use a medkit or select **Eat and drink** |

The cyan ray marks the right controller's aim. The amber dot shows where it lands. The panel stays in front of the opening position while you look around. Close it to resume stick movement. Release the trigger before changing between interaction and attack. Changing grip mode with the trigger held, losing tracking or opening the system menu requires a fresh squeeze.

Near a wall, the panel tries a closer position and then either side. If the space is too narrow, step back and select again. A season result offers **Start new season**. If the stereo session ends for three seconds while the game stays open, control returns to the desktop. To reconnect, start a new Link session and relaunch.

### Greyline base route

1. Walk onto the lighted pad inside the command tower. Release the right grip. Squeeze the right trigger, release it and point at **Go to command deck**. Squeeze again. The view fades briefly and keeps your facing direction. Use **Return to lobby** to go back.
2. Visit the east district. Communications has five floors, the residences have three, the medical center has four and the [research center](Research.png) has three. On a pad, the panel shows your current floor and lists the other stops in that building. Use **B** to cancel. Moving off the pad or losing tracking before departure cancels the transfer. Return the sticks to center after arrival.
3. On the medical center's ground floor, step off the pad and approach Joy at reception. Squeeze the trigger to talk or select **Treatment**. Care restores health without taking a medkit. Finish any reload first. Close the panel before walking away.
4. All six fields start planted. Select a crop to inspect growth, water it and harvest when ripe. Stocking produce does not unlock research seeds. An empty plot accepts carrot or cabbage, or use **Lab seeds** for potato, corn and beet.
5. To recover a seed line, point at the sample cache, select **Collect sample**, then take it to the intake at the lab south of the fields. Register it and use the analyzer inside. Allow three free storage slots. If the seed supply reaches zero, return to the analyzer to replace one seed.

The lift signs and Joy's trigger prompt are local to the VR session. Regular desktop play continues to use **E** and the desktop menus.

Main PIE previews with a simulated controller and a flat camera

| Joy at reception | Replanting with recovered seeds |
|---|---|
| ![Treatment restores health at the counter](Care.png) | ![The lab seed panel after harvesting](ResearchSeeds.png) |

| Pack water and bread at the depot | Use supplies in the field |
|---|---|
| ![Packing supplies from the depot](PackRations.png) | ![Checking pack quantities and recovery values](Rations.png) |

### First field test

- Face the well by the water treatment building. Select it, press **Pump water**, and check that the reserve rises only once per squeeze.
- Harvest a ripe bed. Plant a carrot, check seed inventory, irrigate and confirm that soil moisture rises while the well reserve falls. Try greenhouse installation when timber is available.
- Select the warehouse terminal and choose **Pack rations** to transfer one serving at a time. Press **A** to open the field inventory and use **Eat and drink** when a reserve runs low. Check the counts before and after. Try the residence light switch, then operate the gate from its control box.
- Aim the right controller at a nearby city supply and squeeze the trigger with the grip released. Intact glass blocks the pointer. To break the pane, hold the grip and fire at it, then release the trigger and grip before collecting supplies.
- Collect equipment at the armory. Test a shot into cover, a reload and loss of tracking with the trigger held. Test crouching and turning away from the centre of the tracking space.
- Check both eyes in the headset and record CPU, render and GPU frame times at the well, in a city street and at the south gate at midnight. For 72 Hz the frame budget is 13.89 ms, for 90 Hz it is 11.11 ms.

## Scope

The current interaction uses pointing and world-space controls. Driving, jetpack flight, physical object manipulation, manual magazine insertion and the complete management interface remain outside this PCVR pass. Desktop play retains them where already available. No Android build is required.

The controller reads UE 5.8's native OpenXR Touch keys. The project creates its desktop Enhanced Input context at runtime. If a global Enhanced Input default mapping context is introduced, migrate and retest the OpenXR actions at session creation. The native fallback depends on the engine's legacy XR action registration.

## Verification

Run `AshFarm.VR` for component lifecycle, snap turn, movement, tracking loss, weapon pose and station access checks. Run `AshFarm.` for the wider UE automation suite.

To repeat the Main checks, set `ASHFARM_INTEGRATION_SUITES=VRStations,VRPanel,Ledger,SeedLab,Gate,Sanctuary,Arsenal,Traversal,Flight,MotorPool`. Start a dedicated Development Editor with `-FarmVRProbe`, open Main in a flat viewport with PIE stopped, then run [verify_main.py](../../Tools/Integration/verify_main.py). The runner creates a new PIE world for each suite. Check `Saved/Integration/checks.json` and the individual reports or set `ASHFARM_INTEGRATION_OUTPUT` to choose another folder.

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
