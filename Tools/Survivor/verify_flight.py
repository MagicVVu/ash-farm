"""Main PIE flight art regression. Run from an idle editor with Tools/Rover's ASHFARM_ROVER_QUIT convention."""
from pathlib import Path
import math
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root/'Tools/Rover/verify_main.py').read_text(encoding='utf-8-sig')
exec(harness.split('\ndef exercise():', 1)[0])
output = root/'Saved/Survivor/Flight/PIE'
output.mkdir(exist_ok=True, parents=True)
report.update(poses=[], angles=[], bank=[], ankle_offsets=[])


def exercise():
    check('map', editor.get_editor_world().get_path_name(), '/Game/0_/Maps/Main.Main')
    world, pc, hud, mode = yield from start()
    mode.speed(1)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    ui = pc.get_editor_property('terminal')
    appearance = pawn.get_component_by_class(unreal.CharacterAppearanceComponent)
    body = appearance.get_appearance_mesh()
    check('surveyor', body.get_skeletal_mesh_asset().get_name(), 'SK_Survivor')
    check('driver and outfit share 89 bones', (body.get_num_bones(),pawn.mesh.get_num_bones()), (89,89))
    cam = pawn.get_component_by_class(unreal.CameraComponent)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    subsystem, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                  if isinstance(s.get_outer(), unreal.LocalPlayer)]

    def pose():
        name = str(appearance.get_flight_pose()).lower()
        if not report['poses'] or name != report['poses'][-1]:
            report['poses'].append(name)
        return name

    def now():
        return unreal.GameplayStatics.get_time_seconds(world)

    def advance(t, *names, until_pose=None, turn=0):
        actions = [unreal.find_object(pc,name) for name in names]
        end, deadline = now()+t, time.monotonic()+35
        previous = now()
        while now() < end:
            if time.monotonic() > deadline:
                raise TimeoutError('No movement while pressing '+str(names))
            if pose() == until_pose:
                return
            if turn:
                dt = now()-previous
                yaw = boom.get_world_rotation().yaw + turn*dt
                boom.set_world_rotation(unreal.Rotator(roll=0.,pitch=-12.,yaw=yaw),False,True)
                previous = now()
                report['bank'].append(round(appearance.flight_bank(), 3))
            for action in actions:
                subsystem.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
            yield
        pose()

    def photo(label, *names):
        # Keep feeding the real movement input while the viewport captures the rendered frame.
        src = root/'Saved/Greyline.png'
        stamp = src.stat().st_mtime_ns if src.exists() else 0
        ui.command('Capture')
        deadline = time.monotonic()+20
        while not src.exists() or src.stat().st_mtime_ns == stamp:
            if time.monotonic()>deadline:
                raise TimeoutError(label)
            yield from advance(.05,*names)
        shutil.copyfile(src, output/(label+'.png'))
        report['screenshots'].append(label+'.png')

    forward = 'FarmPanForward'
    yield from input_action(pc,'FarmExploreView')
    pawn.set_actor_location(unreal.Vector(-5300,0,240),False,True)
    boom.set_world_rotation(unreal.Rotator(roll=0.,pitch=-12.,yaw=0.),False,True)
    yield from advance(1.)
    # On a cold Main editor the first second can span only two rendered frames while
    # character assets compile. Give the 250 ms launch transition a real sampling window.
    yield from frames(75)
    yield from advance(.14,'FarmJetpack')
    if pose()=='launch':
        yield from photo('LiftOff')
    yield from advance(1.7,'FarmBrake')
    check('ascending on J and Space',pose(),'rise')
    yield from advance(.65)
    check('powered hover',pose(),'hover')
    yield from photo('Hover')
    yield from input_action(pc,'FarmFirstPersonView')
    yield from advance(.35)
    check('G keeps the hover pose',pc.is_first_person() and pose()=='hover',True)
    yield from photo('BalancingHands')
    yield from input_action(pc,'FarmFirstPersonView')
    yield from advance(3.6,'FarmBrake')
    check('clear of farm buildings',pc.get_jetpack_altitude_meters()>35,True)

    # Offset only the PIE camera for a profile of the same animated pawn. Leave the boom in control of travel.
    default_fov = cam.get_editor_property('field_of_view')
    ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
    unreal.SystemLibrary.execute_console_command(world,'showhud',pc)
    for stage, expected in enumerate((10,22,38,57,75,80),1):
        keys = [forward]
        if stage == 6:
            keys.append('FarmSprint')
        else:
            yield from input_action(pc,'FarmGear'+str(stage))
        yield from advance(.86,*keys)
        check('mounted cruise '+str(stage),pose(),'cruise'+str(stage))
        if stage in (1,3,5,6):
            target = pawn.get_actor_location()
            side = target + unreal.Vector(139, -392, 63)
            cam.set_world_location_and_rotation(side,unreal.MathLibrary.find_look_at_rotation(side,target),False,True)
            cam.set_field_of_view(54.)
            yield from advance(.24,*keys)
            yield from photo('Boost' if stage==6 else 'Gear'+str(stage),*keys)
        delta = body.get_socket_location('spine_05')-body.get_socket_location('spine_03')
        # This segment is tilted 7.67 degrees towards the back in the surveyor bind pose.
        angle = math.degrees(math.atan2(math.hypot(delta.x,delta.y),delta.z))+7.67
        report['angles'].append(round(angle,2))
        check('visible spine tilt at stage '+str(stage),abs(angle-expected)<10,True)
        diff = body.get_socket_location('hand_r')-pawn.mesh.get_socket_location('hand_r')
        check('outfit follows driver at stage '+str(stage),diff.length()<.3,True)
        # A montage can have the correct spine while the driver's procedural IK still locks both feet.
        # Sample the final visible feet as well as their targets after the post-slot Control Rig.
        leg = []
        for side in ('l','r'):
            foot = body.get_socket_location('foot_'+side)
            hip = body.get_socket_location('thigh_'+side)
            target = pawn.mesh.get_socket_location('ik_foot_'+side)
            leg.append(dict(sweep=round(math.hypot(foot.x-hip.x,foot.y-hip.y),2),
                            drift=round((target-foot).length(),2)))
        report['ankle_offsets'].append(leg)
        check('ankles follow IK targets at stage '+str(stage),max(v['drift'] for v in leg)<1.,True)
        if stage >= 5:
            check('both boots trail the pilot at stage '+str(stage),min(v['sweep'] for v in leg)>60,True)

    cam.set_relative_location_and_rotation(unreal.Vector(),unreal.Rotator(),False,True)
    cam.set_field_of_view(default_fov)
    ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
    unreal.SystemLibrary.execute_console_command(world,'showhud',pc)
    yield from advance(.5,until_pose='brake')
    if pose()=='brake':
        yield from advance(.145)
        yield from photo('Brake')
    yield from advance(.7)
    check('coast to hover',pose(),'hover')
    yield from input_action(pc,'FarmGear3')
    yield from advance(.75,forward,turn=110.)
    yield from photo('Turning', forward)
    yield from advance(1.,forward,turn=-110.)
    yield from advance(.75)
    yield from advance(.96,'FarmDescend')
    check('descending',pose(),'descend')
    yield from photo('Approach','FarmDescend')
    yield from advance(20.,'FarmDescend',until_pose='land')
    check('powered landing',pc.is_jetpack_active(),False)
    if pose()=='land':
        yield from advance(.11)
        yield from photo('Touchdown')
    yield from advance(.7)
    check('driver resumes walking',pose(),'none')
    for name in ('launch','brake','cruise3left','cruise3right','land'):
        check(name+' reached',name in report['poses'],True)
    yield from stop()


exec('def tick(dt):'+harness.split('def tick(dt):',1)[1].replace('ROVER_PIE','FLIGHT_PIE'))
