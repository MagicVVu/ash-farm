"""Import 05 atrium, specimen and hospital connector."""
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
for key,col,metal,rough,power in [
    ("abyss",(.012,.039,.055),.29,.54,.18),
    ("scute",(.044,.107,.134),.56,.42,.18),
    ("opal",(.58,.88,.69),.33,.29,.43),
    ("aqua",(.047,.87,.63),.1,.19,3.4),
    ("fluid",(.014,.44,.36),0.,.16,1.15)]:
    name="M_"+key
    mat=materials.get(key) or ue.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,ue.Material,ue.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    props=[(tuple(c*power for c in col),"EMISSIVE_COLOR")]
    if key=="fluid":
        mat.set_editor_property("blend_mode",ue.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property("shading_model",ue.MaterialShadingModel.MSM_UNLIT)
        props.append((.112,"OPACITY"))
    else:
        props.extend([(col,"BASE_COLOR"),(metal,"METALLIC"),(rough,"ROUGHNESS")])
    for i,(value,prop) in enumerate(props):
        vec=isinstance(value,tuple)
        node=edit.create_material_expression(mat,ue.MaterialExpressionConstant3Vector if vec else ue.MaterialExpressionConstant,-400,i*180)
        node.set_editor_property("constant" if vec else "r",ue.LinearColor(*value,1) if vec else value)
        assert edit.connect_material_property(node,"",getattr(ue.MaterialProperty,"MP_"+prop))
    mat.set_editor_property("two_sided",key=="fluid")
    if key=="aqua":edit.set_base_material_usage(mat,ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    materials[key]=mat
for path,names in [("Containment","Containment Gallery StasisGlass Vesper VesperTail"),("East","EastMedic")]:
    groups=[dict(name=n,file="SM_"+n+".fbx") for n in names.split()]
    import_meshes(groups,materials,source=root/"Saved"/path,folder=folder,smooth=True)
ue.log("CONTAINMENT_IMPORTED")
