"""Farmstead PIE. Verify real panel input, collision, clocks and separate repair bills."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root/"Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():",1)[0])
output = root / "Saved/Gate"
output.mkdir(parents=True,exist_ok=True)


def exercise():
    world,pc,hud,mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world,0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    watch, = actors(world,unreal.NightWatch)
    stock = actors(world,unreal.AshFarmWarehouse)[0].get_inventory()
    materials = lambda: stock.get_quantity("Materials")
    before = materials()
    v = unreal.Vector
    gates = actors(world,unreal.FarmGate)
    check("two independent entrances",len(gates),2)
    south,north = watch.get_farm_gate(False),watch.get_farm_gate(True)
    check("south",south.is_north_gate(),False)
    check("north",north.is_north_gate(),True)
    check("south origin",south.get_actor_location().x,-9110.)
    check("north offset",north.get_actor_location().y,650.)
    fleet = {str(car.get_vehicle_type()).casefold():car for car in actors(world,unreal.GreylineRover)}
    hulls = {kind:next(b for b in fleet[kind.casefold()].get_components_by_class(unreal.BoxComponent)
                      if b.get_name()=="Hull") for kind in ("Truck","Tank","Bike")}

    def view(p,target):
        pawn.set_actor_location(p,False,True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(p+v(0,0,66),target),False,True)

    def collision(gate,blocked):
        # Trace through both halves 1.4 m above the road, clear of the pavement.
        for side in (-1,1):
            p = gate.get_actor_location()+v(0,side*92,140)
            a,b = p-v(158,0,0),p+v(158,0,0)
            for profile in ("Pawn","BlockAllDynamic"):
                hit = unreal.SystemLibrary.line_trace_single_by_profile(
                    world,a,b,profile,False,[pawn],unreal.DrawDebugTrace.NONE,False)
                check(f"{gate.get_name()} {side} {profile} collision",
                      bool(hit and hit.to_dict()["blocking_hit"]),blocked)
            hit = unreal.SystemLibrary.line_trace_single(world,a,b,
                unreal.TraceTypeQuery.ECC_VISIBILITY,True,[pawn],unreal.DrawDebugTrace.NONE,False)
            check(f"{gate.get_name()} {side} sight line",
                  bool(hit and hit.to_dict()["blocking_hit"]),blocked)
        # Sweep the project's actual vehicle boxes along the centre lane,
        # at each vehicle's own ride height. The parked vehicles stay in place.
        for kind,hull in hulls.items():
            center = gate.get_actor_location()+hull.get_editor_property("relative_location")
            hit = unreal.SystemLibrary.box_trace_single_by_profile(
                world,center-v(400,0,0),center+v(400,0,0),hull.get_scaled_box_extent(),
                unreal.Rotator(), "Pawn",False,[pawn],unreal.DrawDebugTrace.NONE,False)
            check(f"{gate.get_name()} {kind} centre sweep",
                  bool(hit and hit.to_dict()["blocking_hit"]),blocked)
        check("central passage",gate.can_pass(),not blocked)

    def use_panel(gate,inside):
        panel = gate.get_panel_location(inside)
        sign = 1 if panel.x>gate.get_actor_location().x else -1
        view(panel+v(218*sign,-186,-13),panel)
        yield from frames(10)
        hit = pc.trace_farm_actor()
        check("panel visible "+("inside" if inside else "outside"),
              bool(hit and gate.get_path_name()+"." in hit.export_text()),True)
        if gate==south and not inside:
            yield from shot(ui,"SouthPanel")
        yield from input_action(pc,"FarmInteract")

    yield from input_action(pc,"FarmFirstPersonView")
    state.set_editor_property("minute",1140)
    yield from frames(4)
    for gate in gates:
        collision(gate,False)
    truck = pc.get_rover()
    parking = truck.get_actor_location()
    truck.set_actor_location(north.get_actor_location(),False,True)
    center = south.get_actor_location()
    view(center+v(0,0,117),center+v(900,0,166))
    state.set_editor_property("minute",1200)
    yield from until(lambda: north.is_obstructed() and south.is_obstructed(),"both safety sensors",6)
    yield from frames(6)
    check("guard parked truck",north.get_open_fraction(),1.)
    check("guard player",south.get_open_fraction(),1.)
    truck.set_actor_location(parking,False,True)
    view(center+v(940,-84,118),center+v(0,0,300))
    yield from until(lambda: all(g.get_open_fraction()==0. for g in gates),"retry closing",8)
    for gate in gates:
        collision(gate,True)
    # Clear the wave, then use the first pre-dawn interval to isolate the timer
    # from the horde. The night battle itself is exercised by NightWatch.
    state.set_editor_property("minute",360)
    yield from until(lambda: all(g.get_open_fraction()==1. for g in gates),"scheduled opening",8)
    state.set_editor_property("minute",90)
    yield from until(lambda: all(g.get_open_fraction()==0. for g in gates),"pre-dawn closing",8)
    view(center+v(-1430,-26,112),center+v(0,0,528))
    yield from shot(ui,"SouthGate")
    yield from use_panel(south,False)
    yield from until(lambda: south.get_open_fraction()==1.,"outside release",7)
    check("north independent",north.can_pass(),False)
    clock = lambda: unreal.GameplayStatics.get_time_seconds(world)
    start_time = clock()
    yield from until(lambda: clock()-start_time>=11.5,"wait 11.5 s",30)
    check("12 s dwell starts after fully opening",south.get_open_fraction(),1.)
    yield from until(lambda: south.get_open_fraction()<1.,"automatic retry",4)
    check("close on time",clock()-start_time<12.8,True)
    yield from until(lambda: not south.can_pass(),"release expiry",6)
    yield from use_panel(north,True)
    yield from until(lambda: north.get_open_fraction()==1.,"inside release",7)
    yield from use_panel(north,True)
    yield from until(lambda: north.get_open_fraction()==0.,"manual close",7)
    collision(north,True)
    for loss,remaining in ((30.,70.),(25.,45.),(25.,20.)):
        north.strike(loss)
        check("damage stage",north.get_integrity(),remaining)
    collision(north,True)
    north.strike(25.)
    check("breach cannot go negative",north.get_integrity(),0.)
    check("south unharmed",watch.get_gate_health(),100.)
    yield from until(lambda: north.get_open_fraction()==1.,"broken leaves slide out",4)
    collision(north,False)
    check("breach has no materials debit",materials(),before)
    state.set_editor_property("minute",360)
    yield from until(lambda: south.get_open_fraction()==1.,"next dawn",7)
    check("dawn does not repair broken gate",north.get_integrity(),0.)
    yield from use_panel(north,False)
    check("repair from outside",north.get_integrity(),100.)
    check("one repair bill",materials(),before-2)
    check("full repair cannot repeat",north.restore(),False)
    north.strike(6.)
    south.strike(9.)
    ui.command("RepairNorthGate")
    check("north repair via Build",north.get_integrity(),100.)
    check("south bills independent",south.get_integrity(),91.)
    ui.command("RepairGate")
    check("south repair via Build",south.get_integrity(),100.)
    check("two more bills",materials(),before-6)
    check("no duplicate debit",watch.restore(),False)
    yield from stop()


exec("def tick(dt):"+harness.split("def tick(dt):",1)[1])
