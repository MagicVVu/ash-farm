# Greyline first-person assets

The five weapons, six glove poses, four reload parts, four reticles and muzzle flash are static meshes under `/Game/0_/Combat/Arsenal`. The game animates them relative to the camera and tracked controllers.

## Hand meshes

The mechanical gloves share ivory finger guards, dark articulated joints, an orange wrist band and a storm cuff. The relaxed hands curl around the space occupied by a controller, leaving the index finger slightly extended. The first-person and VR rigs use the same grips. To change only the hands, append `-- --hands-only` to the Blender build and `-ArsenalHandsOnly` to the UE mesh import command.

## Rebuild the sources

Run from the folder containing `AshFarm.uproject`. The mesh generator uses Blender's bundled Python and imports the existing Greyline material and geometry helpers from `Tools/M04/Warehouse`. Keep the Greyline texture files and UE materials in place. The audio generator uses only Python's standard library.

```powershell
blender -b --factory-startup --python-exit-code 1 -P Tools/Arsenal/build.py
python Tools/Arsenal/build_audio.py
```

The Blender build writes each FBX and an Unreal-space manifest to `ArtSource/Arsenal`. It validates each mesh, rejects zero-area triangles and checks nine rays through each sight, including the centre and a 1 cm margin. The generated FBX files share their materials with the warehouse. No external textures or audio samples are downloaded.

The audio build writes eight short mono 24 kHz, 16-bit PCM WAV files to `ArtSource/Arsenal/Audio`. The cue names are `S_Knife`, `S_Rifle`, `S_Rocket`, `S_Laser`, `S_DesertEagle`, `S_Reload`, `S_Pickup` and `S_Heal`. The pistol has a low report followed by two metallic slide contacts. The knife cue is a swing, so a miss and a hit can share the sound. Playback gain is set in game.

## Import into Unreal Engine 5.8

Close the editor and finish compiling the editor target before the import. Set `UE_ROOT` to the engine installation directory containing the `Engine` folder. Each command replaces only its corresponding assets. Reimport just the category you regenerated.

```powershell
$editor = Join-Path $env:UE_ROOT 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$project = (Resolve-Path 'AshFarm.uproject').Path
$tools = (Resolve-Path 'Tools/Arsenal').Path
$flags = @('-run=pythonscript', '-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities',
           '-unattended', '-NoP4', '-NoLiveCoding', '-NoSound', '-nullrhi')
& $editor $project @flags "-script=$tools/import_arsenal.py"
& $editor $project @flags "-script=$tools/import_audio.py"
```

Full imports report `ASHFARM_ARSENAL_READY 20 meshes` and `ASHFARM_ARSENAL_AUDIO_READY 8 cues` after verification. The mesh checks compare the UE bounds to the generated manifest within 0.1 cm and validate material assignments. The audio checks verify the input format, imported SoundWave type and duration.

To rebuild and import only the resting hands and Desert Eagle, use the same PowerShell variables and select the parts by name.

```powershell
blender -b --factory-startup --python-exit-code 1 -P Tools/Arsenal/build.py -- --parts RestL RestR DesertEagle EagleMag DesertEagleSight
python Tools/Arsenal/build_audio.py --cues DesertEagle
& $editor $project @flags "-script=$tools/import_arsenal.py" "-ArsenalParts=RestL,RestR,DesertEagle,EagleMag,DesertEagleSight"
& $editor $project @flags "-script=$tools/import_audio.py" "-ArsenalCues=DesertEagle"
```

## Attachment coordinates

Unreal uses centimetres with +X forward, +Y right and +Z up. Blender +Y points left. The FBX import converts the basis. Apply the following offsets directly in weapon space, without mirroring.

| Weapon | Left grip | Muzzle | Sight axis through |
| --- | --- | --- | --- |
| `SM_FP_Rifle` | (27, 0, 0) | (65, 0, 10) | (0, 0, 17) |
| `SM_FP_Rocket` | (30, 0, 0) | (58, 0, 14) | (0, −11, 16) |
| `SM_FP_Laser` | (28, 0, 0) | (61, 0, 11) | (0, 0, 20) |
| `SM_FP_DesertEagle` | Single hand | (23, 0, 8) | (0, 0, 12) |

- Attach `SM_FP_GripR` at the origin of each weapon, including `SM_FP_Knife`. The knife uses one hand.
- Attach `SM_FP_SupportL` to the left grip and `SM_FP_Flash` to the muzzle. Both use identity local rotation.
- In VR, mount the matching `SM_FP_*Sight` at the sight axis above. The reticles face −X and combine a luminous mark with a dark backing. The carbine has a horizontal split bar, the launcher a range ladder, the laser a cyan cross and the pistol a chevron.
- Mount `SM_FP_Mag` on the rifle at (13, 0, −0.5), `SM_FP_EagleMag` in the pistol grip at (0, 0, −1.6) and `SM_FP_Cell` under the laser at (12, 0, 7.8). The rifle magazine's cant is already modelled. Withdraw these parts along local −Z.
- Insert `SM_FP_RocketRound` through the launcher's rear opening along +X, with the nose facing forward. Its seated centre is (−3, 0, 14).
- `SM_FP_RestL` and `SM_FP_RestR` share the same wrist pivot and sleeve as `SM_FP_OpenL` and `SM_FP_OpenR`. Reserve the open hands for reaching or bracing.
- Check the view in game after changing the field of view, camera scale or weapon offsets. Verify that the reticle remains inside the clear sight aperture and that the sleeves run out of frame during interaction and recoil.
