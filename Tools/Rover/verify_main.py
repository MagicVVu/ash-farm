"""Run on Main with the UE Python plug-in in a dedicated editor, PIE stopped."""
from pathlib import Path
import shutil
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root/"Tools/M07/verify_main.py").read_text(encoding="utf-8-sig").split("def exercise():")[0])
output = Path(os.environ.get("ASHFARM_ROVER_OUTPUT", root/"Saved/Rover"))
output.mkdir(exist_ok=True, parents=True)
report["screenshots"] = []


def shot(ui, name):
    yield from frames(13)
    src = root/"Saved/Greyline.png"
    stamp = src.stat().st_mtime_ns if src.exists() else 0
    ui.command("Capture")
    yield from until(lambda: src.exists() and src.stat().st_mtime_ns != stamp, "capture", 20)
    shutil.copyfile(src, output/(name+".png"))
    report["screenshots"].append(name+".png")


def exercise():
    check("map", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, hud, mode = yield from start()
    unreal.GameplayStatics.set_global_time_dilation(world,1.0)
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    used = stock.get_used_capacity()
    fleet = [str(vehicle.get_vehicle_type()).casefold() for vehicle in actors(world,unreal.GreylineRover)]
    check("one truck", fleet.count("truck"), 1)
    check("one tank", fleet.count("tank"), 1)
    check("one aircraft", fleet.count("vtol"), 1)
    check("roadside bikes", 1 <= fleet.count("bike") <= 12, True)
    car = pc.get_rover()
    origin = car.get_actor_location()
    report["parking_cm"] = [round(c, 1) for c in (origin.x,origin.y,origin.z)]
    estate=not unreal.SystemLibrary.parse_param(unreal.SystemLibrary.get_command_line(),"ClassicFarm")
    report["layout"]="Farmstead" if estate else "ClassicFarm"
    sign=-1 if estate else 1
    gate=9110 if estate else 4930
    street=9500 if estate else 5450
    check("parking bay", [round(origin.x),round(origin.y)], [-8180,135] if estate else [4200,450])
    check("faces gate", car.get_actor_forward_vector().x*sign>.99,True)
    yaw=car.get_actor_rotation().yaw
    yield from input_action(pc, "FarmRover")
    check("no remote boarding", pc.is_driving(), False)
    yield from input_action(pc,"FarmFirstPersonView")
    eye = origin + unreal.Vector(sign*514, sign*452, 165)
    pawn.set_actor_location(eye-unreal.Vector(0,0,45), False, True)
    boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, origin+unreal.Vector(0,0,94)),False,True)
    yield from frames(25)
    yield from shot(ui, "Parked")
    pawn.set_actor_location(origin+unreal.Vector(0,sign*200,127), False, True)
    yield from frames(3)  # discard the old floor state after teleporting
    yield from until(lambda:pc.can_enter_rover(),"grounded and door reachable", 12)
    yield from input_action(pc,"FarmRover")
    check("F enters", pc.is_driving(), True)
    check("First-person view inherited", pc.is_first_person(), True)
    yield from shot(ui,"Cab")
    yield from input_action(pc,"FarmFirstPersonView")
    check("G chase", pc.is_first_person(), False)
    yield from shot(ui,"Chase")
    yield from input_action(pc,"FarmInventory")
    check("farm actions locked", str(ui.get_page()), "None")
    yield from input_action(pc,"FarmJetpack")
    check("pack locked in vehicle", pc.is_jetpack_active(), False)
    subsystem, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                  if isinstance(s.get_outer(),unreal.LocalPlayer)]

    def hold(seconds, *names):
        actions = [unreal.find_object(pc,name) for name in names]
        end = unreal.GameplayStatics.get_time_seconds(world) + seconds
        deadline = time.monotonic() + 30
        while unreal.GameplayStatics.get_time_seconds(world) < end:
            if time.monotonic() > deadline:
                raise TimeoutError("watchdog "+str(names))
            for action in actions:
                subsystem.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
            yield

    yield from hold(2.37,"FarmPanForward")
    report["speed_kmh"] = round(pc.get_rover_speed_kmh(),2)
    check("W passes gate",sign*car.get_actor_location().x>gate+230 and pc.get_rover_speed_kmh()>4, True)
    yield from input_action(pc, "FarmRover")
    check("stay seated at speed", pc.is_driving(), True)
    yield from hold(1.15,"FarmBrake")
    check("space stops",pc.get_rover_speed_kmh(),0.)
    at = car.get_actor_location()
    report["forward_cm"] = round(sign*(at.x-origin.x))
    check("reach public street",sign*at.x>street,True)
    yield from shot(ui, "Street")
    yield from hold(.85,"FarmPanBackward","FarmPanRight")
    check("S reverses",pc.get_rover_speed_kmh() < -1 and sign*(car.get_actor_location().x-at.x)<-30,True)
    check("D steers in reverse",(car.get_actor_rotation().yaw-yaw+180)%360-180 < -1,True)
    yield from hold(.6,"FarmBrake")
    yield from input_action(pc,"FarmRover")
    check("F exits",pc.is_driving(),False)
    check("restores previous camera",pc.is_first_person(),True)
    yield from frames(8)
    movement=pawn.get_component_by_class(unreal.CharacterMovementComponent)
    check("exit has floor",movement.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_WALKING,True)
    check("no inventory mutation",stock.get_used_capacity(),used)
    check("population cap",len(actors(world,unreal.BasinAnimal))<=24,True)
    yield from input_action(pc,"FarmFirstPersonView")
    check("returns to farm",pc.is_first_person(),False)
    exec((root/"Tools/Jetpack/flight_checks.py").read_text(encoding="utf8"),globals())
    yield from flight_checks(world,pc,pawn,ui,hold)
    yield from stop()


def tick(dt):
    if flow.gi_running:
        return
    try:
        next(flow)
        return
    except StopIteration:
        report["result"]="PASS"
    except Exception:
        report.update(result="FAIL", error=traceback.format_exc())
        unreal.log_error(report["error"])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    unreal.unregister_slate_post_tick_callback(handle)
    (output/"main-pie.json").write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    unreal.log("ROVER_PIE "+report["result"])
    if os.environ.get("ASHFARM_ROVER_QUIT")=="1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop PIE before running")
flow = exercise()
handle = unreal.register_slate_post_tick_callback(tick)
