"""Import the sanctuary after sanctuary.py, with the editor closed."""
import sys
from pathlib import Path
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sys.path.insert(0, str(root / "Tools/M04/Warehouse"))
from import_station import import_meshes

folder = "/Game/0_/Farmstead"
names = "wood rust brass bone dark olive oxblood zinc leaf warm canvas paper cell slate steel concrete concrete_dark rubber painted tread alluvium silt straw channel glass porcelain hazard signal honey".split()
materials = {key: ue.load_asset(folder+"/M_"+key) for key in names}
assert all(materials.values())

edit=ue.MaterialEditingLibrary
lib=ue.EditorAssetLibrary
zero=(0,0,0)
for key,col,metal,rough,glow in [
    ("amber",(.24,.12,.04),.28,.24,(1.1,.37,.062)),
    ("crimson",(.016,.022,.036),.48,.33,zero),
    ("scarlet",(.046,.065,.098),.63,.26,zero),
    ("wing",(.024,.028,.044),.24,.49,zero),
    ("ivory",(.104,.137,.19),.58,.31,zero),
    ("mane",(.018,.022,.033),.16,.41,zero),
    ("glacier",(.08,.29,1),.18,.16,(.17,5,26)),
    ("frost",(.032,.085,.24),.35,.27,(.016,.29,1.45)),
    ("alloy",(.135,.165,.195),.77,.32,zero),
    ("nickel",(.61,.59,.53),.55,.38,zero),
    ("gilt",(.56,.29,.085),.74,.29,zero),
    ("onyx",(.055,.066,.075),.62,.34,zero),
    ("horn",(.045,.051,.072),.51,.25,zero)]:
    path=folder+"/M_"+key
    mat=lib.load_asset(path) if lib.does_asset_exist(path) else ue.AssetToolsHelpers.get_asset_tools().create_asset("M_"+key,folder,ue.Material,ue.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    for i,(value,prop) in enumerate([(col,"BASE_COLOR"),(metal,"METALLIC"),(rough,"ROUGHNESS"),(glow,"EMISSIVE_COLOR")]):
        vec=isinstance(value,tuple)
        node=edit.create_material_expression(mat,ue.MaterialExpressionConstant3Vector if vec else ue.MaterialExpressionConstant,-400,i*180)
        node.set_editor_property("constant" if vec else "r",ue.LinearColor(*value,1) if vec else value)
        if key in ("wing","crimson","scarlet","ivory","alloy","nickel","onyx","gilt") and prop in ("BASE_COLOR","ROUGHNESS"):
            # Existing UVs are in 2 m tiles. Reuse the team's worn steel, including packed roughness.
            albedo=prop=="BASE_COLOR"
            y=i*220
            def expr(cls,x,dy):
                return edit.create_material_expression(mat,cls,x,y+dy)
            tex=expr(ue.MaterialExpressionTextureSample,-1190,0)
            tex.set_editor_property("texture",ue.load_asset("/Game/0_/Warehouse/Greyline/Textures/T_metal_plate_02_"+("color" if albedo else "orm")))
            tex.set_editor_property("sampler_type",ue.MaterialSamplerType.SAMPLERTYPE_MASKS if not albedo else (ue.MaterialSamplerType.SAMPLERTYPE_COLOR if tex.get_editor_property("texture").get_editor_property("srgb") else ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR))
            blend=expr(ue.MaterialExpressionLinearInterpolate,-730,0)
            blend.set_editor_property("const_a",1.0)
            blend.set_editor_property("const_alpha",(.53 if albedo else .36) if key!="estuary" else .12)
            edit.connect_material_expressions(tex,"RGB" if albedo else "G",blend,"B")
            prod=expr(ue.MaterialExpressionMultiply,-180,0)
            edit.connect_material_expressions(node,"",prod,"A")
            edit.connect_material_expressions(blend,"",prod,"B")
            node=prod
        edit.connect_material_property(node,"",getattr(ue.MaterialProperty,"MP_"+prop))
    if key in ("alloy","nickel","onyx","gilt","wing","crimson","scarlet"):
        sample=edit.create_material_expression(mat,ue.MaterialExpressionTextureSample,-710,940)
        sample.set_editor_property("texture",ue.load_asset("/Game/0_/Warehouse/Greyline/Textures/T_metal_plate_02_normaldx"))
        sample.set_editor_property("sampler_type",ue.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        edit.connect_material_property(sample,"RGB",ue.MaterialProperty.MP_NORMAL)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    materials[key]=mat
source=root/"Saved/Sanctuary"
meshes=import_meshes([dict(name=f.stem[3:],file=f.name) for f in sorted(source.glob("SM_*.fbx"))],materials,source=source,folder=folder,smooth=True)
ue.log("SANCTUARY_OK "+str(list(meshes)))
