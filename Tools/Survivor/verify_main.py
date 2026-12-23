"""Check the shared pose, mask switch and both dyes in a temporary Main PIE world."""
from math import atan, degrees, radians, tan
from pathlib import Path
import unreal

root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness=(root/'Tools/Rover/verify_main.py').read_text(encoding='utf-8-sig')
exec(harness.split('\ndef exercise():',1)[0])
output=root/'Saved/Survivor'
output.mkdir(exist_ok=True,parents=True)


def exercise():
    check('map',editor.get_editor_world().get_path_name(),'/Game/0_/Maps/Main.Main')
    world,pc,hud,mode=yield from start()
    mode.speed(1)
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    ui=pc.get_editor_property('terminal')
    appearance=pawn.get_component_by_class(unreal.CharacterAppearanceComponent)
    body=appearance.get_appearance_mesh()
    check('visible garment',bool(body and body.is_visible()),True)
    check('surveyor',body.get_skeletal_mesh_asset().get_name(),'SK_Survivor')
    check('driver',pawn.mesh.get_skeletal_mesh_asset().get_name(),'SKM_Manny_Simple')
    check('matching 89-joint rigs',(body.get_num_bones(),pawn.mesh.get_num_bones()),(89,89))
    check('one body',pawn.mesh.is_visible(),False)
    cloth=('Jacket','Woven','Waxed','Metal','Visor')
    shell=('MI_Manny_01_New','MI_Manny_02_New')
    slots=cloth+shell
    check('finishes',body.get_num_materials(),len(slots))
    check('bound surfaces',[body.get_material(body.get_material_index(s)).get_name() for s in slots],
          ['M_'+s for s in cloth]+list(shell))
    visor=body.get_material_index('Visor')
    jacket=body.get_material_index('Jacket')
    check('unmasked on spawn',body.is_material_section_shown(visor,0),False)
    check('only visor hidden',[i for i in range(len(slots)) if not body.is_material_section_shown(i,0)],[visor])
    for joint in ('head','neck_01','hand_l','hand_r','foot_r','pelvis','spine_05','index_01_l','index_03_r'):
        delta=body.get_socket_location(joint)-pawn.mesh.get_socket_location(joint)
        check(joint+' follows pose',delta.length()<.2,True)
    pawn.set_actor_location(unreal.Vector(-7280,-110,160),False,True)
    yield from frames(30)
    state=unreal.GameplayStatics.get_game_state(world)
    state.set_editor_property('minute',961)
    yield from until(lambda: state.get_editor_property('minute')>961,'lighting')
    ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
    unreal.SystemLibrary.execute_console_command(world,'showhud',pc)
    c=pawn.get_actor_location()
    cam=pawn.get_component_by_class(unreal.CameraComponent)
    cam.set_absolute(True,True,False)
    # Frame the full figure at a 33 degree vertical angle despite a wide PIE viewport.
    width,height=pc.get_viewport_size()
    standing_fov=degrees(2*atan(tan(radians(33)/2)*width/height))
    for label,a,b,h,z,fov in [('Field',358,125,51,0,55),('Stand',403,-116,-38,0,standing_fov),
                               ('Face',162,-49,62,55,37),('Front',137,0,66,66,32),
                               ('Bust',226,69,52,42,39),('Profile',83,123,68,55,33),
                               ('Detail',105,-33,66,64,32),('Back',-255,105,47,19,52),
                               ('Mask',162,-49,62,55,37),('MaskProfile',83,123,68,55,33),
                               ('Night',241,43,69,35,43)]:
        if label=='Mask':
            yield from input_action(pc,'FarmMaskToggle')
            check('mask equipped with K',body.is_material_section_shown(visor,0),True)
        if label=='Night':
            unreal.SystemLibrary.execute_console_command(world,'FarmCharacter SWAT',pc)
            check('alternate dye',body.get_material(jacket).get_name(),'M_Night')
            check('shell unchanged with night dye',[body.get_material(body.get_material_index(s)).get_name() for s in shell],list(shell))
            check('mask retained after dye change',body.is_material_section_shown(visor,0),True)
            unreal.SystemLibrary.execute_console_command(world,'FarmMask',pc)
            check('mask removed by command',body.is_material_section_shown(visor,0),False)
        p=c+pawn.get_actor_forward_vector()*a+pawn.get_actor_right_vector()*b+unreal.Vector(0,0,h)
        target=c+unreal.Vector(0,0,z)
        cam.set_world_location_and_rotation(p,unreal.MathLibrary.find_look_at_rotation(p,target),False,True)
        cam.set_field_of_view(fov)
        # Let any new material permutations finish before the comparison.
        if label in ('Mask','Night'):
            yield from frames(60)
        yield from shot(ui,label)
    unreal.SystemLibrary.execute_console_command(world,'FarmCharacter Astronaut',pc)
    check('restored field gear',body.get_material(jacket).get_name(),'M_Jacket')
    check('unmasked after restore',body.is_material_section_shown(visor,0),False)
    cam.set_absolute(False,False,False)
    cam.set_relative_location_and_rotation(unreal.Vector(0,0,0),unreal.Rotator(),False,True)
    cam.set_field_of_view(90.)
    ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
    unreal.SystemLibrary.execute_console_command(world,'showhud',pc)
    yield from frames(8)
    yield from input_action(pc,'FarmFirstPersonView')
    yield from until(lambda:pc.is_first_person(),'first-person input',8)
    check('first person',pc.is_first_person(),True)
    check('first person hides full body',body.get_editor_property('first_person_primitive_type')==
          unreal.FirstPersonPrimitiveType.WORLD_SPACE_REPRESENTATION,True)
    yield from shot(ui,'FirstPerson')
    yield from input_action(pc,'FarmFirstPersonView')
    yield from until(lambda:not pc.is_first_person(),'leave first person',8)
    check('view restored',body.get_editor_property('first_person_primitive_type')==
          unreal.FirstPersonPrimitiveType.NONE,True)
    check('still one visible body after switching views',(pawn.mesh.is_visible(),body.is_visible()),(False,True))
    yield from stop()


exec('def tick(dt):'+harness.split('def tick(dt):',1)[1])
