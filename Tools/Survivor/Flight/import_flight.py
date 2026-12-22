"""Import animations directly onto the live driver. Save only the new animation and sound packages."""
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
stage = project / 'Saved/Survivor/Flight'
dest = '/Game/0_/Survivor/Flight'
lib = u.EditorAssetLibrary
assets = u.AssetToolsHelpers.get_asset_tools()
rig = lib.load_asset('/Game/Characters/Mannequins/Meshes/SK_Mannequin')
assert rig and rig == lib.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple').get_editor_property('skeleton')
lib.make_directory(dest)
u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
ui = u.FbxImportUI()
ui.automated_import_should_detect_type = False
ui.mesh_type_to_import = u.FBXImportType.FBXIT_ANIMATION
ui.import_as_skeletal = True
ui.import_mesh = False
ui.import_materials = False
ui.import_textures = False
ui.import_animations = True
ui.create_physics_asset = False
ui.skeleton = rig
data = ui.anim_sequence_import_data
data.convert_scene = True
data.convert_scene_unit = True


def bring_in(path, kind):
    task = u.AssetImportTask()
    task.filename = str(path)
    task.destination_path = dest
    task.destination_name = path.stem
    task.automated = True
    task.save = False
    task.replace_existing = True
    task.replace_existing_settings = True
    if kind == u.AnimSequence:
        task.options = ui
        task.factory = u.FbxFactory()
    else:
        task.factory = u.SoundFactory()
    assets.import_asset_tasks([task])
    u.log('FLIGHT ' + str(task.imported_object_paths))
    item = next(a for a in task.get_objects() if isinstance(a, kind))
    assert item.get_path_name() == dest + '/' + path.stem + '.' + path.stem
    return item


clips = sorted(stage.glob('A_Flight_*.fbx'))
sounds = sorted(stage.glob('S_Flight_*.wav'))
assert len(clips) == 25 and len(sounds) == 3
for path in clips:
    clip = bring_in(path, u.AnimSequence)
    assert clip.get_editor_property('skeleton') == rig
    assert .35 < clip.get_play_length() < 1.7
    assert lib.save_loaded_asset(clip, False)
for path in sounds:
    sound = bring_in(path, u.SoundWave)
    sound.set_editor_property('looping', path.stem == 'S_Flight_Wind')
    assert lib.save_loaded_asset(sound, False)
u.log('FLIGHT READY 25 clips and 3 sounds')
