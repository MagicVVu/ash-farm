"""Main PIE. Cut a hovering pack over the spawn lane at measured heights."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root/"Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():",1)[0])
output = root / "Saved/Impact"
output.mkdir(exist_ok=True,parents=True)


def exercise():
    world,pc,hud,mode = yield from start()
    mode.speed(1)
    state=unreal.GameplayStatics.get_game_state(world)
    ui=pc.get_editor_property("terminal")
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    boom=pawn.get_component_by_class(unreal.SpringArmComponent)
    kit=pc.get_expedition_loadout()
    yield from input_action(pc,"FarmExploreView")
    yield from frames(60)
    start_pos=pawn.get_actor_location()
    move=pawn.get_component_by_class(unreal.CharacterMovementComponent)
    grounded=lambda: move.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_WALKING
    key=lambda name:input_action(pc,"Farm"+name)
    yield from key("Brake")
    yield from until(lambda: pawn.get_actor_location().z>start_pos.z+35,"jump",4)
    yield from until(grounded,"jump landing",5)
    check("ordinary jump",kit.get_health(),100.)
    report["falls"]=[]
    def release(meters):
        # Stage a stationary hover, then use the real pack switch. Neither
        # vertical speed, movement mode nor health is set by the test.
        yield from key("Jetpack")
        yield from frames(28)
        check("engine engaged "+str(meters),pc.is_jetpack_active(),True)
        pawn.set_actor_location(start_pos+unreal.Vector(0,0,meters*100),False,True)
        yield from frames(5)
        height=(pawn.get_actor_location().z-start_pos.z)*.01
        check("release height "+str(meters),abs(height-meters)<.08,True)
        yield from key("Jetpack")
        check("free fall "+str(meters),pc.is_jetpack_active(),False)

    yield from release(22)
    yield from until(lambda: pawn.get_velocity().z < -850,"falling fast",6)
    yield from key("Jetpack")
    yield from frames(8)
    check("ignition arrests drop",pc.is_jetpack_active() and abs(pawn.get_velocity().z)<3,True)
    sub,=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
          if isinstance(s.get_outer(),unreal.LocalPlayer)]
    action=unreal.find_object(pc,"FarmDescend")
    deadline=time.monotonic()+14
    while pc.is_jetpack_active():
        if time.monotonic()>deadline: raise TimeoutError("powered landing")
        sub.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
        yield
    check("controlled landing",kit.get_health(),100.)
    yield from frames(15)
    for height,expected in ((.6,0),(5,100/6),(8,500/12),(18,100)):
        before=kit.get_health()
        yield from release(height)
        yield from until(lambda:grounded() or kit.is_downed(),"touchdown",7)
        after=kit.get_health()
        report["falls"].append(dict(height_m=height,before=before,after=after))
        check(str(height)+" m",abs(after-max(0,before-expected))<3.0,True)
        if height==8:
            yield from shot(ui,"Landing")
        if height==18:
            check("fatal",kit.is_downed(),True)
            yield from shot(ui,"Fall")
            yield from until(lambda:not kit.is_downed(),"respawn",10)
            check("recovered health",kit.get_health(),100.)
        else:
            yield from frames(43)
            check("no second damage "+str(height),kit.get_health(),after)
    yield from stop()


exec("def tick(dt):"+harness.split("def tick(dt):",1)[1])
