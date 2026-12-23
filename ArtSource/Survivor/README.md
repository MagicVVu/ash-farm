# Greyline field robot

Press **V** for the shoulder camera, **G** for first person, **J** for the jetpack and **F** to mount or dismount. **K** toggles the twin-filter mask while on foot. It is cosmetic. In a development build, `FarmCharacter SWAT` selects the night jacket and `FarmCharacter Astronaut` restores the field jacket. The two commands keep their historical names. Both use the same robot and preserve the mask.

[Fieldbook in Main](../../Docs/NightWatch/Fieldbook.html#survivor) · [Flight actions](Flight/README.md) · [First-person equipment](../../Tools/Arsenal/README.md)

## Sources

The faceplate, neck, hands, shell UVs, material instances and underlying rig come from Epic’s Unreal Engine Manny (`SKM_Manny_Simple`) already in this project. They are subject to the applicable Unreal Engine content terms. The [field clothes](../../Tools/Survivor/fieldwear.py) restore the surveyor’s radio, leather sling, work jacket, madder scarf, belt pouches, canteen, reinforced trousers and boots. The project’s linen material supplies the weave. The [twin filter](../../Tools/Survivor/respirator.py) follows the rigid head joint. Its straps are fitted to the shell in Blender.

## Runtime

Hold **Ctrl** on foot to crouch. The original character plays [idle](Crouch/A_CrouchIdle.fbx) and [walk](Crouch/A_CrouchWalk.fbx) loops through `DefaultSlot`. The walk cycle covers 20 frames at 30 fps and matches 155 cm/s at normal playback speed. To rebuild, run [animate.py](../../Tools/Survivor/Crouch/animate.py) in Blender, then [import_crouch.py](../../Tools/Survivor/Crouch/import_crouch.py) in the editor. The [Crouch check](../../Tools/Traversal/verify_crouch.py) compares both cameras and tests headroom in Main.

The character blueprint drives the original 89 joints. [SK_Survivor](SK_Survivor.fbx) combines the exposed parts of Manny and the clothes in a single skinned mesh. The cuts sit inside the collar and cuffs. Only the dressed mesh is visible. Its seven material slots are Jacket, Woven, Waxed, Metal, MI_Manny_01_New, MI_Manny_02_New and Visor. The two shell slots use the original project materials. The mask is excluded from baked contact shadows. Dye and mask controls operate by slot name.

The first-person and VR hands use four meshes with ivory finger plates and dark joints. Weapon pivots are unchanged. The J7 pack attaches to the original spine. The motorcycle uses the same outfit with a separate [two-second seated loop](Ride/A_Ride.fbx) on the visible outfit skeleton. The rider component is created on boarding, hidden in the cockpit and released on dismount. The generic rider remains available for pawns without the field outfit.

## Rebuild

The saved assets under `Content/0_/Survivor` and `Content/0_/Combat/Arsenal` are ready for play.

1. Run [rig.py](../../Tools/Survivor/rig.py) in a rendered UE 5.8 editor to export the fitting guide to `Saved/Survivor/Guide.fbx`. The exporter needs a rendering device. Keep the guide local.
2. Run the following in the project directory with Blender 4.3.2. The optional previews go to Saved.

```powershell
blender -b --factory-startup --python-exit-code 1 --python Tools/Survivor/assemble.py -- --portrait
blender -b --factory-startup --python-exit-code 1 --python Tools/Survivor/Ride/animate.py
blender -b --factory-startup --python-exit-code 1 --python Tools/Survivor/Ride/check_ride.py
blender -b --factory-startup --python-exit-code 1 --python Tools/Arsenal/build.py -- --hands-only
```

3. With the editor closed, use the UE PythonScript commandlet with PythonScriptPlugin, EditorScriptingUtilities and the legacy FBX importer. Run [import_asset.py](../../Tools/Survivor/import_asset.py) first, then [import_ride.py](../../Tools/Survivor/Ride/import_ride.py) and [import_arsenal.py](../../Tools/Arsenal/import_arsenal.py) with `-ArsenalHandsOnly` for the hands. Rebuild the [flight source](Flight/README.md) to preview the new clothing with all 25 actions. An outfit change on the same skeleton needs no reimport of the flight tracks or audio.
4. In a dedicated rendered editor with Main loaded and play stopped, use [verify_main.py](../../Tools/Integration/verify_main.py) with `ASHFARM_INTEGRATION_SUITES=Survivor,MotorPool,Flight,Arsenal,Traversal,Rover`. Inspect the collar, both filter straps, the hand grips, pegs and camera transitions. The additional desktop VR interaction checks use `-FarmVRProbe` with `VRPanel,VRStations`. Headset tracking requires a physical headset.

## Earlier human studies

The previous face, hair and cape scripts remain in the project for reference. The robot build uses no human head geometry.

[MakeHuman](https://github.com/makehumancommunity/makehuman/blob/master/LICENSE.md) explicitly releases these four source assets under [CC0](https://creativecommons.org/publicdomain/zero/1.0/). Original credits include Manuel Bastioni, Data Collection AB, Joel Palmius and Jonas Hauquier. The [source header](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data/3dobjs/base.obj#L1-L13) records the release. The previous cropped and blended head in `head.json` is derived from the following files at that revision.

- [base.obj](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data/3dobjs/base.obj)
- [asian-male-young.target](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data/targets/macrodetails/asian-male-young.target)
- [caucasian-male-young.target](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data/targets/macrodetails/caucasian-male-young.target)
- [caucasian-male-old.target](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data/targets/macrodetails/caucasian-male-old.target)
