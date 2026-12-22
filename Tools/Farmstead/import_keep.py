"""Import just the keep assets exported by sanctuary.py."""
from pathlib import Path
import sys
import unreal as ue
root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sys.path.insert(0, str(root / "Tools/M04/Warehouse"))
from import_station import import_meshes
folder = "/Game/0_/Farmstead"
materials = {f.stem[2:]:ue.load_asset(folder+"/"+f.stem) for f in (root/"Content/0_/Farmstead").glob("M_*.uasset")}
for name in "onyx gilt nickel honey phosphor alloy amber".split():
    mat = materials[name]
    if not mat.get_editor_property("used_with_instanced_static_meshes"):
        ue.MaterialEditingLibrary.set_material_usage(mat,ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        ue.MaterialEditingLibrary.recompile_material(mat)
        assert ue.EditorAssetLibrary.save_loaded_asset(mat,False)
groups = [dict(name=n,file="SM_"+n+".fbx") for n in "Sanctuary Regalia Curtain Watch Crown Medic Works Hab Relay".split()]
import_meshes(groups,materials,source=root/"Saved/Sanctuary",folder=folder,smooth=True)
ue.log("KEEP_IMPORTED")
