# Greyline flight and touchdown

Press **J** to ignite the pack. **Space** climbs and **Left Ctrl** descends until the pilot touches down. **W A S D** steer. Use **1–5** or the wheel to select a cruise speed, then hold **Shift** to boost. **F** changes camera while flying. **V** is disabled until touchdown. Pressing **J** in the air cuts power and starts a free fall. Reignite before impact to arrest the fall.

[GreylineFlight.blend](GreylineFlight.blend) contains the field robot in its survey jacket, the existing 89-joint hierarchy and 25 original actions. Select `root` in the Outliner and change the action in the Action Editor. The root is the armature object in Blender and the first joint in Unreal. The other 88 joints retain their bind transforms. The default action previews unboosted fifth gear.

| Horizontal speed | Spine pitch | Centre action | Bank variations |
|---|---:|---|---|
| 8 m/s | 10° | Cruise1 | Left and right |
| 16 m/s | 22° | Cruise2 | Left and right |
| 30 m/s | 38° | Cruise3 | Left and right |
| 55 m/s | 57° | Cruise4 | Left and right |
| 90 m/s | 75° | Cruise5 | Left and right |
| 112.5 m/s | 80° | Cruise6 | Left and right |

Cruise6 is the fifth gear boost pose. The other seven actions are Launch, Hover, Rise, Descend, Brake, Land and Impact. Pitch is measured on the spine relative to the bind pose. Each loop has a small amount of breathing and wake response. The neck counter-rotates so the pilot looks ahead. The ground contact poses use the thigh and shin vectors to solve the pelvis offset, keeping both ankles planted.

The driver applies foot placement after its montage slot. The Blender rig therefore keys the hand and boot targets on their independent inverse kinematics chains to follow the animated limbs. This lets the boots trail the pilot even when the character movement capsule remains upright.

## Runtime

[GreylineFlight.cpp](../../../Source/AshFarm/Private/GreylineFlight.cpp) selects the nearest flight action from measured speed, yaw rate, vertical velocity and terrain clearance. A 170 ms montage crossfade connects the continuous states. The bank signal drives shoulder tilt, hand balance and differential exhaust. The driver plays the full-body animation through the existing DefaultSlot. Its attached clothing and the pack mounted on spine_03 share the same pose. The movement capsule stays vertical. The two cameras share the same flight state.

Touching down under power triggers the Land action. Free falls use the character's landing delegate and the vertical velocity at contact. Falls past the normal jump height get a knee bend, with a deeper recovery from an equivalent drop of 7 m or higher. The audio layer contains two original boot strikes and a six-second wind loop generated from filtered noise, blade tones and a crossfade at the seam. Airspeed changes the pitch and volume.

## Rebuild

The saved runtime assets live in `Content/0_/Survivor/Flight`. Launching the game requires no external animation tools. To regenerate from the checked-in [surveyor FBX](../SK_Survivor.fbx), run the following from the AshFarm project directory with Blender 4.3.2 and Python 3 available. Close the UE editor before the import step.

```powershell
blender -b --factory-startup --python-exit-code 1 --python Tools/Survivor/Flight/animate.py
blender -b --factory-startup --python-exit-code 1 --python Tools/Survivor/Flight/check_poses.py -- --render
python Tools/Survivor/Flight/sound.py
$project = (Resolve-Path AshFarm.uproject).Path
$script = (Resolve-Path Tools/Survivor/Flight/import_flight.py).Path
UnrealEditor-Cmd.exe $project -run=pythonscript "-script=$script" "-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities" -nullrhi -nosound -unattended -NoP4 -NoLiveCoding
```

[animate.py](../../../Tools/Survivor/Flight/animate.py) regenerates the source file. Save any manual action edits under a new name before running it. Intermediate FBX files, PCM audio and optional Blender previews are written under `Saved/Survivor/Flight`. The importer checks that each clip uses SK_Mannequin and saves only the new packages.

## Verification

- [check_poses.py](../../../Tools/Survivor/Flight/check_poses.py) checks pitch, the inside shoulder on both turns, loop closure, hand and boot targets, and foot drift at ground contact. Omit `-- --render` to skip preview rendering.
- Run `AshFarm.Survival.FlightArt` in Unreal Automation to sample the imported joint tracks, check their scale and test pose selection.
- Open Main in an editor with the Python plugin enabled. With PIE stopped, execute [verify_flight.py](../../../Tools/Survivor/verify_flight.py). It launches a temporary PIE session, moves the pilot to the farm path, exercises the enhanced input actions and checks the actual visible spine on each speed. Side views use a temporary camera offset. It writes screenshots and `main-pie.json` under `Saved/Survivor/Flight/PIE` and exits PIE without saving the map. Set `ASHFARM_ROVER_QUIT=1` only if a dedicated editor should also close.
