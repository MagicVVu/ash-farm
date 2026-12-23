"""Import only the seated animation onto the existing visible outfit skeleton."""
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
dest = '/Game/0_/Survivor/Ride'
lib = u.EditorAssetLibrary
assets = u.AssetToolsHelpers.get_asset_tools()
rig = lib.load_asset('/Game/0_/Survivor/SK_Survivor_Skeleton')
assert rig and rig == lib.load_asset('/Game/0_/Survivor/SK_Survivor').get_editor_property('skeleton')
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
task = u.AssetImportTask()
task.filename = str(project/'ArtSource/Survivor/Ride/A_Ride.fbx')
task.destination_path = dest
task.destination_name = 'A_Ride'
task.automated = True
task.save = False
task.replace_existing = True
task.replace_existing_settings = True
task.options = ui
task.factory = u.FbxFactory()
assets.import_asset_tasks([task])
clip = next(a for a in task.get_objects() if isinstance(a,u.AnimSequence))
assert clip.get_path_name() == dest+'/A_Ride.A_Ride'
assert clip.get_editor_property('skeleton') == rig
assert abs(clip.get_play_length()-2.)<.01
assert lib.save_loaded_asset(clip,False)
u.log('RIDE READY '+clip.get_path_name())