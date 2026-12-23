"""Run in the Main editor with PIE stopped. Save all evidence under Saved/CitySiege."""
from pathlib import Path
import shutil
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root/"Tools/M07/verify_main.py").read_text(encoding="utf-8-sig").split("def exercise():")[0])
output = root / "Saved" / "CitySiege"
output.mkdir(parents=True, exist_ok=True)
report["screenshots"] = []


def shot(pc, name):
    file = root/"Saved"/"Greyline.png"
    stamp = file.stat().st_mtime_ns if file.exists() else 0
    pc.get_editor_property("terminal").command("Capture")
    yield from until(lambda: file.exists() and file.stat().st_mtime_ns != stamp, "capture", 20)
    shutil.copyfile(file, output/(name+".png"))
    report["screenshots"].append(name+".png")


def encounter(mode, expected_name):
    world, pc, hud, rules = yield from start()
    rules.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    state.set_editor_property("minute", 715)
    yield from until(lambda: state.get_editor_property("minute") > 715, "daylight")
    director, = actors(world, unreal.CitySiegeDirector)
    check("protected farm", director.get_active_count(), 0)
    unreal.SystemLibrary.execute_console_command(world, "FarmSiege "+mode, pc)
    yield from frames(3)
    check("single raid", director.get_active_count(), 1)
    titan, = actors(world, unreal.CityTitan)
    relay, = actors(world, unreal.CityRelay)
    check("variant", str(titan.get_variant()), expected_name)
    check("full relay", relay.get_floors(), 3)
    check("view", pc.is_first_person(), True)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    start_at = pawn.get_actor_location()
    up = unreal.Vector(0,0,1)
    centre = relay.get_actor_location()
    front = relay.get_actor_forward_vector()
    # Camera-only elevation. Keep the pawn out of infection and titan melee reach.
    def view(point, target):
        pawn.set_actor_location(point, False, True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(point+up*68, target), False, True)
    def street_view():
        if mode=="Air":
            view(start_at+up*1190-relay.get_actor_right_vector()*1170, centre+front*640+up*1440)
        else:
            view(start_at+up*560, centre+front*320+up*718)
    street_view()
    yield from until(lambda: bool(director.get_warning()), "close warning")
    end = unreal.GameplayStatics.get_time_seconds(world)+4.8
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world)>end, "arrival")
    yield from shot(pc, mode)
    # Look back over the intact roof before the attack. This catches the
    # silhouette and joint alignment that disappear in the lateral street view.
    shoulder = titan.get_aim_point()
    side = relay.get_actor_right_vector()
    if mode=="Air":
        view(shoulder-front*2240-side*1110+up*635, shoulder+up*65)
    else:
        view(centre+front*217-side*1550+up*1140, shoulder-front*181-up*94)
    # The game's own hidden-HUD mode also stows the first-person weapon.
    # Restore it before recording the interaction and verifying the console.
    ui = pc.get_editor_property("terminal")
    ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
    unreal.SystemLibrary.execute_console_command(world,"showhud",pc)
    try:
        yield from frames(6)
        yield from shot(pc, mode+"Portrait")
    finally:
        ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        unreal.SystemLibrary.execute_console_command(world,"showhud",pc)
    street_view()
    yield from frames(3)
    yield from until(lambda: relay.get_floors()==2 and relay.is_moving(), "first floor failure")
    yield from shot(pc, mode+"Strike")
    # Sample the middle of the fall even if capture frame rate varies.
    mid_fall = unreal.GameplayStatics.get_time_seconds(world)+1.2
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world)>=mid_fall, "debris in motion")
    yield from shot(pc, mode+"Impact")
    if mode=="Air":
        yield from stop()
        return
    yield from until(lambda: relay.get_floors()==0 and not relay.is_moving(), "settling", 80)
    yield from shot(pc, "GroundRubble")
    check("three separate strikes", titan.get_strikes(), 3)
    check("materials bill", relay.get_repair_cost(), 6)
    inventory = actors(world,unreal.AshFarmWarehouse)[0].get_inventory()
    materials = inventory.get_quantity("Materials")
    unreal.GameplayStatics.apply_damage(titan, 1800., pc, pawn, None)
    check("titan defeated", titan.is_dead(), True)
    check("materials recovery", inventory.get_quantity("Materials"), materials+4)
    yield from until(lambda: not actors(world,unreal.CityTitan), "clear fallen titan")
    view(centre+front*527+up*110,centre+front*303+up*118)
    yield from frames(8)
    yield from shot(pc, "Panel")
    hit = pc.trace_farm_actor()
    check("repair console trace", bool(hit and relay.get_path_name()+"." in hit.export_text()), True)
    yield from input_action(pc, "FarmContext")
    check("RMB cannot repair",relay.is_moving(),False)
    check("RMB cannot spend materials",inventory.get_quantity("Materials"),materials+4)
    yield from input_action(pc, "FarmInteract")
    check("E starts repair", relay.is_moving(), True)
    check("single debit", inventory.get_quantity("Materials"), materials-2)
    yield from input_action(pc,"FarmSelect")
    check("no double charge", inventory.get_quantity("Materials"), materials-2)
    view(start_at+up*560, centre+up*520)
    yield from until(lambda: relay.get_floors()==3 and not relay.is_moving(), "rebuild")
    yield from shot(pc, "GroundRestored")
    yield from stop()


def exercise():
    check("Main",editor.get_editor_world().get_path_name(),"/Game/0_/Maps/Main.Main")
    yield from encounter("Ground", "Railbreaker")
    yield from encounter("Air", "Storm Sail")


def tick(dt):
    if flow.gi_running:
        return
    try:
        next(flow)
        return
    except StopIteration:
        report["result"] = "PASS"
    except Exception:
        report.update(result="FAIL",error=traceback.format_exc())
        unreal.log_error(report["error"])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    unreal.unregister_slate_post_tick_callback(handle)
    (output/"main-pie.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf8")
    unreal.log("CITY_SIEGE_PIE "+report["result"])
    if os.environ.get("ASHFARM_SIEGE_QUIT")=="1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop PIE before running")
flow = exercise()
handle = unreal.register_slate_post_tick_callback(tick)
