"""Import east.py meshes and the nurse palette."""
from pathlib import Path
import sys
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sys.path.insert(0,str(root/"Tools/M04/Warehouse"))
from import_station import import_meshes
folder="/Game/0_/Farmstead"
materials={f.stem[2:]:ue.load_asset(folder+"/"+f.stem) for f in (root/"Content/0_/Farmstead").glob("M_*.uasset")}
lib=ue.EditorAssetLibrary
edit=ue.MaterialEditingLibrary
for key,col in dict(rose=(.95,.34,.52),berry=(.38,.022,.09),hair=(.92,.09,.26),shine=(1,.44,.56),
                    blush=(.98,.26,.19),skin=(1,.56,.36),lip=(.29,.019,.04),linen=(.94,.92,.87),
                    iris=(.012,.26,.69),ink=(.008,.005,.022)).items():
    metal=0.
    rough=.3 if key in ("iris","hair") else .57
    glow=tuple(c*.18 for c in col)
    path=folder+"/M_"+key
    mat=lib.load_asset(path) if lib.does_asset_exist(path) else ue.AssetToolsHelpers.get_asset_tools().create_asset("M_"+key,folder,ue.Material,ue.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    for i,(value,prop) in enumerate([(col,"BASE_COLOR"),(metal,"METALLIC"),(rough,"ROUGHNESS"),(glow,"EMISSIVE_COLOR")]):
        vec=isinstance(value,tuple)
        node=edit.create_material_expression(mat,ue.MaterialExpressionConstant3Vector if vec else ue.MaterialExpressionConstant,-400,i*180)
        node.set_editor_property("constant" if vec else "r",ue.LinearColor(*value,1) if vec else value)
        edit.connect_material_property(node,"",getattr(ue.MaterialProperty,"MP_"+prop))
    mat.set_editor_property("two_sided",True)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    materials[key]=mat
groups=[dict(name=n,file="SM_"+n+".fbx") for n in "Joy EastRelay EastHab EastMedic".split()]
import_meshes(groups,materials,source=root/"Saved/East",folder=folder,smooth=True)
ue.log("EAST_IMPORTED")
