"""Import the B02 kit. Run after bastion.py, with the editor closed."""
import sys
from pathlib import Path
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sys.path.insert(0, str(root / "Tools/M04/Warehouse"))
from import_station import import_meshes

folder = "/Game/0_/Farmstead"
names = "wood rust brass bone dark olive oxblood zinc leaf warm canvas paper cell slate steel concrete concrete_dark rubber painted tread alluvium silt straw channel glass".split()
materials = {key: ue.load_asset(folder+"/M_"+key) for key in names}
assert all(materials.values())

edit=ue.MaterialEditingLibrary
lib=ue.EditorAssetLibrary
zero=(0,0,0)
for key,col,metal,rough,glow in [
    ("estuary",(.023,.049,.074),.48,.26,zero),
    ("model",(.39,.366,.318),.37,.45,zero),
    ("signal",(.81,.25,.03),.1,.23,(6,1.5,.07)),
    ("screen",(.008,.033,.042),.24,.25,(.005,.06,.07)),
    ("grid",(.03,.25,.28),.2,.28,(.025,.34,.39)),
    ("phosphor",(.14,.7,.81),.05,.26,(.06,2,2.3)),
    ("honey",(.68,.26,.04),.26,.24,(1.37,.46,.045)),
    ("porcelain",(.65,.61,.52),.34,.39,zero),
    ("hazard",(.84,.192,.016),.31,.33,zero)]:
    path=folder+"/M_"+key
    mat=lib.load_asset(path) if lib.does_asset_exist(path) else ue.AssetToolsHelpers.get_asset_tools().create_asset("M_"+key,folder,ue.Material,ue.MaterialFactoryNew())
    if key in ("porcelain", "hazard", "screen", "signal", "honey", "phosphor"):
        mat.set_editor_property("used_with_instanced_static_meshes",True)
    edit.delete_all_material_expressions(mat)
    for i,(value,prop) in enumerate([(col,"BASE_COLOR"),(metal,"METALLIC"),(rough,"ROUGHNESS"),(glow,"EMISSIVE_COLOR")]):
        vec=isinstance(value,tuple)
        node=edit.create_material_expression(mat,ue.MaterialExpressionConstant3Vector if vec else ue.MaterialExpressionConstant,-400,i*180)
        node.set_editor_property("constant" if vec else "r",ue.LinearColor(*value,1) if vec else value)
        if key in ("porcelain","hazard","estuary") and prop in ("BASE_COLOR","ROUGHNESS"):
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
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    materials[key]=mat
source=root/"Saved/Bastion"
meshes=import_meshes([dict(name=f.stem[3:],file=f.name) for f in sorted(source.glob("SM_*.fbx"))],materials,source=source,folder=folder,smooth=True)
ue.log("B02_OK "+str(list(meshes)))
