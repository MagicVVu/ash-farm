"""Run from the UE editor Python console, with Main loaded and PIE stopped.

Starts three rendered Play In Editor sessions. Uses real viewport traces and
select/build/interact/upgrade input actions. Writes under Saved/M07 (override with
ASHFARM_M07_EVIDENCE_DIR). Set ASHFARM_M07_QUIT=1 only in a dedicated editor.
"""
import json
import math
import os
from pathlib import Path
import time
import traceback
import unreal

level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
output = Path(os.environ.get("ASHFARM_M07_EVIDENCE_DIR", project / "Saved" / "M07"))
report = {"engine": unreal.SystemLibrary.get_engine_version(), "checks": []}


def check(label, actual, expected):
    report["checks"].append({"check": label, "actual": actual, "expected": expected})
    matches = math.isclose(actual, expected, abs_tol=1e-4) if isinstance(actual, float) else actual == expected
    if not matches:
        raise AssertionError(f"{label}: {actual!r}, expected {expected!r}")


def until(predicate, description, seconds=35):
    deadline = time.monotonic() + seconds
    while not predicate():
        if time.monotonic() > deadline:
            raise TimeoutError(description)
        yield


def frames(count=3):
    for _ in range(count):
        yield


def actors(world, actor_class):
    return unreal.GameplayStatics.get_all_actors_of_class(world, actor_class)


def input_action(controller, name):
    subsystem, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                  if isinstance(s.get_outer(), unreal.LocalPlayer)]
    action = unreal.find_object(controller, name)
    assert action is not None, f"Unbound farm input action {name}"
    subsystem.inject_input_vector_for_action(action, unreal.Vector(1, 0, 0), [], [])
    yield from frames()


def point_cursor(controller, location):
    screen = controller.project_world_location_to_screen(location)
    width, height = controller.get_viewport_size()
    if not screen or not (4 < screen.x < width - 4 and 4 < screen.y < height - 4):
        return False
    controller.set_mouse_location(round(screen.x), round(screen.y))
    return True


def click_actor(controller, target):
    center, extent = target.get_actor_bounds(True)
    # Keep the target inside the test viewport regardless of its aspect ratio.
    world = editor.get_game_world()
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    pawn.set_actor_location(unreal.Vector(center.x - 220, center.y - 220, pawn.get_actor_location().z),
                            False, True)
    settle = unreal.GameplayStatics.get_time_seconds(world) + 0.8
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= settle, "settle camera")
    for height in (0.5, 0, -0.3, 0.85):
        for x, y in ((0, 0), (0.25, 0.25), (-0.25, 0.25), (0.25, -0.25)):
            if point_cursor(controller, center + unreal.Vector(extent.x*x, extent.y*y, extent.z*height)):
                hit = controller.trace_farm_actor()
                if hit and target.get_path_name() + "." in hit.export_text():
                    yield from input_action(controller, "FarmSelect")
                    if controller.get_selected_farm_actor() == target:
                        return
    raise AssertionError(f"Visibility selection failed for {target.get_path_name()}, viewport={controller.get_viewport_size()}")


def build_in_viewport(world, pc, inventory):
    building = next(b for b in unreal.ObjectIterator(unreal.FarmBuildingSubsystem) if b.get_outer() == world)
    # Each preview and confirmation goes through the real cursor trace.
    for x in range(-800, 801, 200):
        for y in range(-800, 801, 200):
            site = unreal.Vector(x, y, 0)
            if building.can_build("Shelter", site) and point_cursor(pc, site):
                yield from input_action(pc, "FarmBuild")
                yield from input_action(pc, "FarmSelect")
                if inventory.get_quantity("Materials") == 8:
                    report["shelter_target_cm"] = [x, y, 0]
                    return
    raise AssertionError("I and left click did not build a Shelter in the viewport")


def capture_hud(world, controller):
    output.mkdir(parents=True, exist_ok=True)
    prefix = f"maturity-{time.time_ns()}"
    target = output / (prefix + ".png")
    unreal.SystemLibrary.execute_console_command(world, f'shot filename="{target.as_posix()}"', controller)
    yield from until(lambda: any(p.stat().st_size > 0 for p in output.glob(prefix + "*.png")),
                     "save rendered Main viewport")
    next(output.glob(prefix + "*.png")).replace(output / "main-hud.png")


def start():
    level.editor_request_begin_play()
    yield from until(lambda: editor.get_game_world() is not None, "start Main PIE")
    world = editor.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0) is not None,
                     "spawn player controller")
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    hud = pc.get_hud()
    assert isinstance(hud, unreal.FarmEventHUD), "PIE must use FarmGameMode and FarmEventHUD"
    yield from frames(8)
    return world, pc, hud, unreal.GameplayStatics.get_game_mode(world)


def stop():
    level.editor_request_end_play()
    yield from until(lambda: not level.is_in_play_in_editor(), "end Main PIE")
    yield from frames()


def exercise():
    check("Main loaded", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    assert not level.is_in_play_in_editor(), "Stop the current PIE before starting acceptance"
    world, pc, hud, rules = yield from start()
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    pumps = actors(world, unreal.HandPump)
    stations = actors(world, unreal.AshFarmWarehouse)
    check("scene beds, pumps, stations", [len(beds), len(pumps), len(stations)], [6, 1, 1])
    pump, station = pumps[0], stations[0]
    inventory = station.get_inventory()
    check("opening materials / used / capacity",
          [inventory.get_quantity("Materials"), inventory.get_used_capacity(), inventory.get_capacity()],
          [12, 4, 100])
    check("station terminal capacity", "4/100" in str(station.get_terminal_readout()).replace(" ", ""), True)
    for b in beds:
        b.set_actor_tick_enabled(False)  # explicit growth steps use the same gameplay entry
    bed = beds[0]
    check("bed zero crop", str(bed.get_editor_property("current_plant").get_editor_property("crop_row")), "Carrot")

    hud.open_hints()
    hud.open_hints()
    start_count = hud.get_event_count()
    yield from click_actor(pc, pump)
    check("left click selects pump", pc.get_selected_farm_actor() == pump, True)
    yield from input_action(pc, "FarmInteract")
    check("E pumps water", pump.get_current_water(), 30)
    check("one HUD callback after opening twice", hud.get_event_count() - start_count, 1)
    check("HUD shows pumped water", float(hud.get_water_text().split()[-1]), 30)
    check("water with pack", bed.water_from_pack(), True)
    check("well stays separate", pump.get_current_water(), 30)
    check("HUD still reports pump reserve", float(hud.get_water_text().split()[-1]), 30)
    unreal.SystemLibrary.execute_console_command(world, "FarmHints", pc)
    check("FarmHints closes the display", hud.are_hints_open(), False)
    count = hud.get_event_count()
    check("remaining water can be removed", pump.take_water(30), 30)
    check("no callback after closing hints", hud.get_event_count(), count)
    unreal.SystemLibrary.execute_console_command(world, "FarmHints", pc)
    check("reopened HUD reads water snapshot", float(hud.get_water_text().split()[-1]), 0)

    bed.set_editor_property("debug_growth_seconds", 10000)
    count = hud.get_event_count()
    bed.debug_advance_growth()
    check("first crop mature", bed.get_editor_property("current_plant").is_mature(), True)
    check("first maturity notification", hud.get_event_count() - count, 1)
    report["maturity_hint"] = str(hud.get_maturity_text())
    check("hint identifies bed and crop", "0" in report["maturity_hint"] and
          ("Carrot" in report["maturity_hint"] or "胡萝卜" in report["maturity_hint"]), True)
    yield from capture_hud(world, pc)
    bed.debug_advance_growth()
    used = inventory.get_used_capacity()
    assert inventory.set_capacity(used + 2)
    check("full station refuses harvest", bed.harvest_to_warehouse(), False)
    check("ripe crop remains", bed.get_editor_property("current_plant").is_mature(), True)
    assert inventory.set_capacity(100)
    check("retry harvest", bed.harvest_to_warehouse(), True)
    check("maturity notifications after rejection and retry", hud.get_event_count() - count, 1)
    assert bed.plant_seed("Carrot")
    for n in range(2):
        check(f"bottle {n+1}", bed.water_from_pack(), True)
        bed.debug_advance_growth()
    check("second crop on same bed", hud.get_event_count() - count, 2)

    yield from stop()

    # Isolate materials warnings from seed use in the crop test.
    world, pc, hud, rules = yield from start()
    station, = actors(world, unreal.AshFarmWarehouse)
    inventory = station.get_inventory()
    bed = next(b for b in actors(world, unreal.PlantBed) if b.get_editor_property("bed_id") == 0)
    check("fresh construction world materials", inventory.get_quantity("Materials"), 12)
    dock = unreal.Vector(600, -600, 0)
    check("loading apron rejects shelter", pc.build_at(dock, "Shelter") is None, True)
    check("rejected dock keeps materials", inventory.get_quantity("Materials"), 12)
    yield from build_in_viewport(world, pc, inventory)
    check("shelter deducts four materials", inventory.get_quantity("Materials"), 8)
    check("no premature low-materials alert", rules.get_low_stock_event_count(), 0)
    yield from click_actor(pc, bed)
    check("left click selects bed zero", pc.get_selected_farm_actor() == bed, True)
    yield from input_action(pc, "FarmUpgrade")
    check("U installs greenhouse and crosses threshold",
          [inventory.get_quantity("Materials"), rules.get_low_stock_event_count()], [5, 1])
    yield from input_action(pc, "FarmUpgrade")
    check("repeat U keeps materials and alert count",
          [inventory.get_quantity("Materials"), rules.get_low_stock_event_count()], [5, 1])
    yield from until(lambda: rules.get_low_stock_reminder_count() == 1, "first delayed low-materials reminder")
    inventory.add_resource("Materials", 1)
    inventory.remove_resource("Materials", 1)
    inventory.add_resource("Materials", 1)
    check("second genuine crossing", rules.get_low_stock_event_count(), 2)
    wait_until = unreal.GameplayStatics.get_time_seconds(world) + 1.0
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= wait_until,
                     "allow replenished reminder to expire")
    check("replenishment suppresses delayed reminder", rules.get_low_stock_reminder_count(), 1)
    inventory.remove_resource("Materials", 1)
    check("pending reminder at end of PIE", rules.get_low_stock_event_count(), 3)
    yield from stop()

    world, pc, hud, rules = yield from start()
    wait_until = unreal.GameplayStatics.get_time_seconds(world) + 1.0
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= wait_until,
                     "wait past previous session's timer")
    check("new session has clean rule counters",
          [rules.get_low_stock_event_count(), rules.get_low_stock_reminder_count()], [0, 0])
    pump, = actors(world, unreal.HandPump)
    count = hud.get_event_count()
    pump.press_pump()
    check("new HUD receives exactly one callback", hud.get_event_count() - count, 1)
    yield from stop()


def tick(_dt):
    try:
        next(flow)
        return
    except StopIteration:
        report["result"] = "PASS"
    except Exception:
        report.update(result="FAIL", error=traceback.format_exc())
        unreal.log_error(report["error"])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    unreal.unregister_slate_post_tick_callback(handle)
    output.mkdir(parents=True, exist_ok=True)
    (output / "main-pie.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    unreal.log(f"AshFarm M07 Main PIE {report['result']} ({output})")
    if os.environ.get("ASHFARM_M07_QUIT") == "1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop the current PIE before starting M07 verification")
flow = exercise()
handle = unreal.register_slate_post_tick_callback(tick)
