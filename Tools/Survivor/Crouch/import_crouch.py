"""Import the in-place loops on the Manny animation driver used by DefaultSlot."""
from pathlib import Path
import unreal as u

source = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'ArtSource/Survivor/Crouch'
dest = '/Game/0_/Survivor/Crouch'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
rig = lib.load_asset('/Game/Characters/Mannequins/Meshes/SK_Mannequin')
assert rig and rig == lib.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple').get_editor_property('skeleton')
assert rig == lib.load_asset('/Game/0_/Survivor/Flight/A_Flight_Hover').get_editor_property('skeleton')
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
ui.anim_sequence_import_data.convert_scene = True
ui.anim_sequence_import_data.convert_scene_unit = True

for name, frames in [('A_CrouchIdle', 90), ('A_CrouchWalk', 20)]:
    task = u.AssetImportTask()
    task.filename = str(source / (name + '.fbx'))
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.save = False
    task.replace_existing = True
    task.replace_existing_settings = True
    task.options = ui
    task.factory = u.FbxFactory()
    tools.import_asset_tasks([task])
    clip, = [obj for obj in task.get_objects() if isinstance(obj, u.AnimSequence)]
    assert clip.get_path_name() == dest + '/' + name + '.' + name
    assert clip.get_editor_property('skeleton') == rig
    assert abs(clip.get_play_length() - frames / 30) < .001
    assert lib.save_loaded_asset(clip, False)
    u.log(f'CROUCH READY {clip.get_path_name()} {clip.get_play_length():.3f}s {rig.get_name()}')
