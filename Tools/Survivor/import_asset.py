"""Import the survivor in an isolated UE Python commandlet. Never edit the driver skeleton."""
from pathlib import Path
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
assets=u.AssetToolsHelpers.get_asset_tools()
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
dest='/Game/0_/Survivor'
name='SK_Survivor'
lib.make_directory(dest)
u.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
ui=u.FbxImportUI()
ui.automated_import_should_detect_type=False
ui.mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH
ui.import_mesh=True
ui.import_as_skeletal=True
ui.import_materials=False
# Discard the previous head's now-unused skin, hair and eye sections on reimport.
ui.reset_to_fbx_on_material_conflict=True
ui.import_textures=False
ui.import_animations=False
ui.create_physics_asset=False
existing_rig=lib.does_asset_exist(dest+'/'+name+'_Skeleton')
if existing_rig:
    ui.skeleton=lib.load_asset(dest+'/'+name+'_Skeleton')
data=ui.skeletal_mesh_import_data
data.reorder_material_to_fbx_order=True
data.convert_scene=True
data.convert_scene_unit=True
data.normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
data.vertex_color_import_option=u.VertexColorImportOption.REPLACE
task=u.AssetImportTask()
task.filename=str(project/'ArtSource/Survivor/SK_Survivor.fbx')
task.destination_path=dest
task.destination_name=name
task.automated=True
task.save=False
task.replace_existing=True
task.replace_existing_settings=True
task.options=ui
task.factory=u.FbxFactory()
assets.import_asset_tasks([task])
u.log('SURVIVOR imported '+str(task.imported_object_paths))
mesh=next(a for a in task.get_objects() if isinstance(a,u.SkeletalMesh))
u.log('SURVIVOR '+str(mesh.get_bounds()))
assert 82<mesh.get_bounds().box_extent.z<104
rig=mesh.get_editor_property('skeleton')
assert rig.get_path_name().startswith(dest+'/')
if not existing_rig:
    assert lib.save_loaded_asset(rig,False)


def shader(key,rough,metal,cloth=False):
    path=dest+'/M_'+key
    if lib.does_asset_exist(path):
        return lib.load_asset(path)
    else:
        material=assets.create_asset('M_'+key,dest,u.Material,u.MaterialFactoryNew())
    material.set_editor_property('used_with_skeletal_mesh',True)

    def node(kind,x,y):
        return edit.create_material_expression(material,kind,x,y)

    def value(number,y):
        result=node(u.MaterialExpressionConstant,-350,y)
        result.set_editor_property('r',number)
        return result

    def connect(out,pin,inp,label):
        assert edit.connect_material_expressions(out,pin,inp,label)

    col=node(u.MaterialExpressionVertexColor,-960,-180)
    if cloth:
        def sample(suffix,kind,y):
            tex=node(u.MaterialExpressionTextureSample,-980,y)
            tex.set_editor_property('texture',lib.load_asset('/Game/0_/Warehouse/Greyline/Textures/T_rough_linen_'+suffix))
            tex.set_editor_property('sampler_type',kind)
            return tex

        linen=sample('color',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,70)
        normal=sample('normaldx',u.MaterialSamplerType.SAMPLERTYPE_NORMAL,370)
        softened=node(u.MaterialExpressionLinearInterpolate,-675,380)
        up=node(u.MaterialExpressionConstant3Vector,-984,630)
        up.set_editor_property('constant',u.LinearColor(0.,0.,1.,1.))
        connect(up,'',softened,'A')
        connect(normal,'RGB',softened,'B')
        softened.set_editor_property('const_alpha',.276)
        assert edit.connect_material_property(softened,'',u.MaterialProperty.MP_NORMAL)
        # Keep the art-directed dye colour under the coarse linen grain.
        mul=node(u.MaterialExpressionMultiply,-660,30)
        mul.set_editor_property('const_b',.375)
        connect(linen,'RGB',mul,'A')
        add=node(u.MaterialExpressionAdd,-496,30)
        add.set_editor_property('const_b',.896)
        connect(mul,'',add,'A')
        dye=node(u.MaterialExpressionMultiply,-300,-120)
        connect(col,'',dye,'A')
        connect(add,'',dye,'B')
        col=dye
        if key=='Night':
            tint=node(u.MaterialExpressionConstant3Vector,-440,-360)
            tint.set_editor_property('constant',u.LinearColor(.225,.292,.48,1))
            darker=node(u.MaterialExpressionMultiply,-145,-210)
            connect(dye,'',darker,'A')
            connect(tint,'',darker,'B')
            col=darker
    assert edit.connect_material_property(col,'',u.MaterialProperty.MP_BASE_COLOR)
    assert edit.connect_material_property(value(rough,230),'',u.MaterialProperty.MP_ROUGHNESS)
    assert edit.connect_material_property(value(metal,370),'',u.MaterialProperty.MP_METALLIC)
    spec=.32 if cloth else .4
    assert edit.connect_material_property(value(spec,510),'',u.MaterialProperty.MP_SPECULAR)
    edit.recompile_material(material)
    assert lib.save_loaded_asset(material,False)
    return material


finishes={'Jacket':(.825,0,True),'Woven':(.88,0,True),
          'Visor':(.51,.24),'Metal':(.334,.65),'Waxed':(.595,.025)}
shell={'MI_Manny_01_New','MI_Manny_02_New'}
slots=list(mesh.get_editor_property('materials'))
names=[str(s.get_editor_property('imported_material_slot_name')) for s in slots]
u.log('SURVIVOR imported slots '+repr(names))
assert len(names)==len(set(names)) and set(names)==shell.union(finishes),names
for slot in slots:
    key=str(slot.get_editor_property('imported_material_slot_name'))
    u.log('SURVIVOR slot '+key)
    if key in shell:
        material=lib.load_asset('/Game/Characters/Mannequins/Materials/Manny/'+key)
    else:
        material=shader(key,*finishes[key])
    assert material,key
    slot.set_editor_property('material_slot_name',u.Name(key))
    slot.set_editor_property('material_interface',material)
shader('Night',.82,0,True)
mesh.set_editor_property('materials',slots)
for applied in mesh.get_editor_property('materials'):
    assert applied.get_editor_property('material_interface') is not None
assert lib.save_loaded_asset(mesh,False)
u.log('SURVIVOR READY '+mesh.get_path_name())
