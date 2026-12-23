"""Daytime city aggro across the protected perimeter into Farmstead, dedicated Main PIE."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root/"Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():",1)[0])
output = root / "Saved/Pursuit"
output.mkdir(parents=True,exist_ok=True)


def exercise():
    world,pc,hud,mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    state.set_editor_property("minute",712)
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world,0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    director, = actors(world,unreal.CityInfectedDirector)
    watch, = actors(world,unreal.NightWatch)
    gate = watch.get_farm_gate(False)
    v = unreal.Vector
    clock = lambda: unreal.GameplayStatics.get_time_seconds(world)

    def coordinates(point):
        return [round(x,1) for x in (point.x,point.y,point.z)]

    def protected(p):
        return -11800<=p.x<=7700 and abs(p.y)<=6500

    def aim(p):
        eye = pawn.get_actor_location()+v(0,0,66)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye,p),False,True)

    yield from input_action(pc,"FarmFirstPersonView")
    check("daytime gate open",gate.get_open_fraction(),1.)
    yield from until(lambda: state.get_editor_property("minute")>712,"daylight",180)
    check("farm has no ambient spawn",director.get_spawn_count(),0)

    # Collect two variants from the director's shuffled bag. No force-spawn,
    # damage, team override, route assignment or artificial aggro.
    pawn.set_actor_location(v(58000,-52800,105),False,True)
    aim(v(60350,-52800,152))
    yield from until(lambda: director.get_spawn_count()>=4,"natural street population",35)
    street = actors(world,unreal.CityInfected)
    check("all spawn points outside farm",
          all(not protected(e.get_spawn_point()) for e in street),True)
    subjects = {str(e.get_variant()):e for e in street if not e.is_dead() and not e.is_raider()
                and str(e.get_variant()) in ("Runner","Walker")}
    check("both street variants",sorted(subjects),["Runner","Walker"])
    report["fixtures"] = {}

    # Use one fixture move per subject on the southern road bend. Following
    # this step the existing director controls every centimetre of the chase.
    player_start = v(-12180,-164,106)
    pawn.set_actor_location(player_start,False,True)
    for name,p in (("Runner",v(-13400,-280,3)),("Walker",v(-13320,16,3))):
        e = subjects[name]
        report["fixtures"][name] = dict(actor=e.get_name(),spawn=coordinates(e.get_spawn_point()),
                                         street=coordinates(p))
        e.set_actor_location(p,False,True)
        check(name+" starts outside",protected(p),False)
        check(name+" is city population",e.is_raider(),False)
        check(name+" has no breach orders",str(e.get_breach_phase()),"Street")
    aim(v(-13700,-194,132))
    check("player on street",protected(player_start),False)
    yield from until(lambda: all(str(e.get_action())=="Pursue" for e in subjects.values()),
                     "visual contact on approach",6)
    for name,e in subjects.items():
        eye = e.get_actor_location()+v(0,0,140)
        sight = unreal.SystemLibrary.line_trace_single(world,eye,pawn.get_actor_location(),
            unreal.TraceTypeQuery.ECC_VISIBILITY,False,[pawn,e],unreal.DrawDebugTrace.NONE,False)
        check(name+" unobstructed view",not sight or not sight.to_dict()["blocking_hit"],True)
        check(name+" first engaged on the street",str(e.get_breach_phase()),"Street")

    # Run backwards while watching both pursuers. No player teleport across
    # the 11,800 cm protection boundary, the gate apron or either door leaf.
    subsystem, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                  if isinstance(s.get_outer(),unreal.LocalPlayer)]
    actions = [unreal.find_object(pc,name) for name in ("FarmPanBackward","FarmSprint")]
    started = clock()
    history = report["samples"] = []
    phases = report["routes"] = {name:[] for name in subjects}
    next_sample = 0.
    entry_spawns = None
    reached = None
    captured = False
    deadline = time.monotonic()+80
    while time.monotonic()<deadline and clock()-started<54:
        player = pawn.get_actor_location()
        now = clock()-started
        if entry_spawns is None and protected(player):
            entry_spawns = director.get_spawn_count()
            report["protected_at"] = dict(t=round(now,3),position=coordinates(player),spawns=entry_spawns)
        if player.x < -8780:
            if now>17:
                raise AssertionError(f"Retreat blocked at {coordinates(player)}")
            for action in actions:
                subsystem.inject_input_vector_for_action(action,v(1,0,0),[],[])
        else:
            if reached is None:
                reached = now
                check("player retreated through the opening",abs(player.y)<330,True)
            if not captured and now-reached>.3:
                captured = True
                yield from shot(ui,"Approach")
        if now>=next_sample:
            next_sample = now+.1
            row = dict(t=round(now,3),player=coordinates(player))
            for name,e in subjects.items():
                phase = str(e.get_breach_phase())
                route = phases[name]
                if not route or route[-1]!=phase:
                    route.append(phase)
                row[name] = dict(phase=phase,at=coordinates(e.get_actor_location()),action=str(e.get_action()))
            history.append(row)
        arrived = [(name,e) for name,e in subjects.items() if str(e.get_breach_phase())=="Inside"
                   and e.get_actor_location().x>-8980 and abs(e.get_actor_location().y)<3970]
        if arrived and reached is not None and now>10:
            name,e = arrived[0]
            aim(e.get_actor_location()+v(0,0,127))
            report["arrival"] = dict(variant=name,t=round(now,3),at=coordinates(e.get_actor_location()))
            check("same actor followed into farm",e.get_name(),report["fixtures"][name]["actor"])
            check("traversed a route",any(q in phases[name] for q in ("Gate","Climb","Crest")),True)
            check("ambient actor still distinct from horde",e.is_raider(),False)
            yield from shot(ui,"Intruder")
            break
        yield
    else:
        raise AssertionError(f"No physical daytime arrival. Routes {phases}, last {history[-1:]}")
    check("no random spawns in protected area",director.get_spawn_count(),entry_spawns)
    check("no night raid",watch.get_night_total(),0)
    check("survivor stayed inside",protected(pawn.get_actor_location()),True)
    check("daytime throughout",360<=state.get_editor_property("minute")<1200,True)
    yield from stop()


exec("def tick(dt):"+harness.split("def tick(dt):",1)[1])
