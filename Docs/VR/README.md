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
| Right trigger with open hand | Select an object or press a control on the field panel |
| A / B | Toggle the inventory panel / close any open panel |
| Hold right grip, then squeeze trigger | Aim with the right controller and attack. Release grip to point again |
| X / Y | Cycle owned weapons / reload |
| Field inventory | Check health and stock, use a medkit |

The cyan ray marks the right controller's aim. The amber dot shows where it lands. The panel stays in front of the opening position while you look around. Close it to resume stick movement. Release the trigger before changing between interaction and attack. Changing grip mode with the trigger held, losing tracking or opening the system menu requires a fresh squeeze.

Near a wall, the panel tries a closer position and then either side. If the space is too narrow, step back and select again. A season result offers **Start new season**. If the stereo session ends for three seconds while the game stays open, control returns to the desktop. To reconnect, start a new Link session and relaunch.

### First field test

- Face the well by the water treatment building. Select it, press **Pump water**, and check that the reserve rises only once per squeeze.
- Select an empty bed. Plant a carrot, check seed inventory, irrigate and confirm that soil moisture rises while the well reserve falls. Try greenhouse installation when timber is available. Harvest once the crop is ready.
- Select the warehouse terminal to store supplies. Compare stock before and after. Try the residence light switch, then operate the gate from its control box.
- Collect equipment at the armory. Test a shot into cover, a reload and loss of tracking with the trigger held. Test crouching and turning away from the centre of the tracking space.
- Check both eyes in the headset and record CPU, render and GPU frame times at the well, in a city street and at the south gate at midnight. For 72 Hz the frame budget is 13.89 ms, for 90 Hz it is 11.11 ms.

## Scope

The current interaction uses pointing and world-space controls. Driving, jetpack flight, physical object manipulation, manual magazine insertion and the complete management interface remain outside this PCVR pass. Desktop play retains them where already available. No Android build is required.

The controller reads UE 5.8's native OpenXR Touch keys. The project creates its desktop Enhanced Input context at runtime. If a global Enhanced Input default mapping context is introduced, migrate and retest the OpenXR actions at session creation. The native fallback depends on the engine's legacy XR action registration.

## Verification

Run the UE automation group `AshFarm.VR` for component lifecycle, snap turn, movement, untracked input and weapon pose checks. Run `AshFarm.` for the wider regression suite. [verify_panel.py](../../Tools/VR/verify_panel.py) checks flat UI layouts in a temporary Main PIE world and writes to `Saved/QuestPanel`. It does not measure headset performance or verify physical tracking.

Desktop regression coverage on Main includes ledger and inventory (61 checks), weapons (98), traversal (43), jetpack (42), gates (99) and vehicles (40). To repeat, set `ASHFARM_INTEGRATION_SUITES=Ledger,Arsenal,Traversal,Flight,Gate,MotorPool` before opening the editor and run [verify_main.py](../../Tools/Integration/verify_main.py) with PIE stopped.

Local results on UE 5.8.3, Win64 Development Editor

| Pass | Result | Local evidence |
|---|---|---|
| Editor build | Passed | `Saved/Logs/QuestBuild.log` |
| UE automation with HMD disabled | 62 passed | `Saved/Logs/QuestAutomation.log` |
| Main desktop PIE on DX12 | 383 checks passed | `Saved/QuestDesktop/checks.json` |
| Panel layout on a flat viewport | Five screens, 13 checks passed | `Saved/QuestPanel/main-pie.json` |

The desktop log includes virtual shadow map queue warnings also present in earlier desktop runs. The dedicated launcher disables virtual shadow maps for its process. The local Windows test environment did not have an active OpenXR runtime. Headset tracking, comfort, controller bindings, in-world pointer alignment, Link disconnect recovery and stereo frame times still need a Quest 3S session.
