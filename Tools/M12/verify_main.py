"""Exercise M11/M12 in a rendered editor with Main open and PIE stopped.

ASHFARM_M12_EVIDENCE_DIR overrides Saved/M12. Set ASHFARM_M12_QUIT=1 in a
dedicated editor to exit after writing the report. No map assets are modified.
"""
import json
import math
import os
from pathlib import Path
import shutil
import traceback

import unreal


root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
# Reuse the same start/stop, check, actors and frame helpers as M08 through M10.
harness = (root / "Tools/M07/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("def exercise():")[0])
output = Path(os.environ.get("ASHFARM_M12_EVIDENCE_DIR", root / "Saved/M12"))
report["screenshots"] = []


def subsystem(world, cls):
    return next(s for s in unreal.ObjectIterator(cls) if s.get_outer() == world)


def screenshot(ui, name):
    yield from frames(8)
    output.mkdir(parents=True, exist_ok=True)
    source = project / "Saved/Greyline.png"
    previous = source.stat().st_mtime_ns if source.exists() else None
    ui.command("Capture")
    yield from until(lambda: source.exists() and source.stat().st_mtime_ns != previous
                     and source.stat().st_size > 1024, "capture " + name, 10)
    filename = name + ".png"
    shutil.copyfile(source, output / filename)
    report["screenshots"].append(filename)


def shelter_site(buildings, beds):
    # Keep the greenhouse outside the shelter for a three-way comparison:
    # greenhouse, nearby uncovered bed and the shelter itself.
    covered = beds[1].get_actor_location()
    for bed in [beds[0], *beds[2:]]:
        center = bed.get_actor_location()
        offsets = ((-640, 0), (640, 0), (0, -690), (0, 690), (-480, -480), (-480, 480))
        if bed.actor_has_tag("ProductionField"):
            offsets = ((-1100, 0), (1100, 0), (0, -940), (0, 940))
        for dx, dy in offsets:
            site = unreal.Vector(center.x + dx, center.y + dy, 0)
            if (math.hypot(site.x - covered.x, site.y - covered.y) > 900
                    and buildings.can_build("Shelter", site)):
                return site, bed
    raise AssertionError("No free space near a plain bed and outside the greenhouse radius")


def exercise():
    check("Main loaded", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    ui = pc.get_editor_property("terminal")
    state = unreal.GameplayStatics.get_game_state(world)
    warehouse, = actors(world, unreal.AshFarmWarehouse)
    stock = warehouse.get_inventory()
    disaster = subsystem(world, unreal.FarmDisasterSubsystem)
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    pump, = actors(world, unreal.HandPump)
    station, = actors(world, unreal.TradeStation)
    mode.speed(1)
    pack = pc.get_expedition_loadout()
    check("opening materials", pack.get_carry_quantity("Materials"), 12)
    check("capacity counts seeds only", stock.get_used_capacity(), 4)

    pc.select_farm_actor(beds[0])
    water = pack.get_carry_quantity("Water")
    carrots = pack.get_carry_quantity("Crop_Carrot")
    ui.command("TestClick_Irrigate")
    check("one bottle per watering", pack.get_carry_quantity("Water"), water-1)
    beds[0].set_editor_property("debug_growth_seconds", 10000)
    beds[0].debug_advance_growth()
    ui.command("Collect")
    check("picked carrots", [str(pack.get_held_item()), pack.get_held_count()], ["Crop_Carrot", 3])
    check("store crop", pack.press_slot(1), True)
    check("carrots in pack", pack.get_carry_quantity("Crop_Carrot"), carrots + 3)
    check("harvest cleared bed", beds[0].get_editor_property("current_plant") is None, True)
    check("radio selection", pc.select_farm_actor(station), True)
    check("radio opens seeds", str(ui.get_page()), "Stock")
    check("existing seed blocks grant", station.request_seed("Seed_Carrot"), False)
    check("lab varieties stay locked", station.request_seed("Seed_Potato"), False)
    check("no water grant", station.request_seed("Water"), False)
    stock.remove_resource("Seed_Carrot", stock.get_quantity("Seed_Carrot"))
    capacity = stock.get_capacity()
    check("fill warehouse", stock.set_capacity(stock.get_used_capacity()), True)
    check("no room for seed", station.request_seed("Seed_Carrot"), False)
    check("materials in full warehouse", stock.add_resource("Materials", 1), 1)
    check("shared construction tally", pack.get_carry_quantity("Materials"), 13)
    stock.set_capacity(capacity)
    yield from screenshot(ui, "seed-radio")
    ui.command("TestClick_RequestCarrot")
    check("one seed granted", stock.get_quantity("Seed_Carrot"), 1)
    check("no duplicate seed", station.request_seed("Seed_Carrot"), False)
    ui.command("Close")
    pc.select_farm_actor(beds[0])
    ui.command("Carrot")
    check("replanted same bed", str(beds[0].get_editor_property("current_plant").get_editor_property("crop_row")),
          "Carrot")
    check("seed consumed", stock.get_quantity("Seed_Carrot"), 0)
    check("harvest counted once", state.get_editor_property("harvested"), 3)

    # Advance the actual farm clock to check stock survives overnight.
    day_seconds = mode.get_editor_property("day_seconds")
    mode.set_editor_property("day_seconds", 6.0)
    yield from until(lambda: state.get_editor_property("day") >= 2, "midnight", 20)
    mode.set_editor_property("day_seconds", day_seconds)
    check("second day", state.get_editor_property("day"), 2)
    check("midnight retains materials", stock.get_quantity("Materials"), 13)

    # No shelter yet. The greenhouse alone accounts for the damage difference.
    pc.select_farm_actor(beds[1])
    ui.command("Upgrade")
    check("greenhouse installed", stock.get_quantity("Materials"), 10)
    hp = disaster.get_durability
    check("ordinary bed exposed", disaster.get_damage_multiplier(beds[0], "AcidRain"), 1.0)
    check("greenhouse resists acid", disaster.get_damage_multiplier(beds[1], "AcidRain"), 0.0)
    pump_before = pump.get_durability()
    mode.set_editor_property("day_seconds", 16.0)
    yield from until(lambda: str(disaster.get_active_type()) == "AcidRain", "scheduled acid rain", 24)
    mode.set_editor_property("day_seconds", day_seconds)
    check("exposed bed damaged", hp(beds[0]), 76.0)
    check("protected bed intact", hp(beds[1]), 100.0)
    check("well damage", pump.get_durability(), pump_before - 24.0)
    check("well reports same durability", hp(pump), pump.get_durability())
    ui.command("TestClick_Defense")
    check("defense page", str(ui.get_page()), "Defense")
    yield from screenshot(ui, "acid-rain")
    ui.command("Close")
    mode.speed(0)
    left = disaster.get_minutes_left()
    yield from frames(8)
    check("paused hazard timer", disaster.get_minutes_left(), left)
    mode.speed(1)
    check("overlap refused", disaster.trigger("Sandstorm", 10), False)
    check("no second hit", hp(beds[0]), 76.0)
    pc.select_farm_actor(beds[0])
    ui.command("TestClick_Repair")
    check("manual repair and cost", [hp(beds[0]), stock.get_quantity("Materials")], [100.0, 9])
    ui.command("Repair")
    check("intact repair free of charge", stock.get_quantity("Materials"), 9)
    dispatch = subsystem(world, unreal.FarmDispatch)
    pc.select_farm_actor(beds[2])
    ui.command("Crew")
    ui.command("TestClick_JobRepair")
    check("worker repair queued", dispatch.count(), 1)
    mode.speed(4)
    yield from until(lambda: dispatch.count() == 0, "worker repair", 25)
    mode.speed(1)
    check("worker restored damaged bed", hp(beds[2]), 100.0)
    check("single worker repair payment", stock.get_quantity("Materials"), 8)
    check("successful worker job", state.get_editor_property("jobs"), 1)
    ui.command("Close")
    mode.set_editor_property("day_seconds", 16.0)
    yield from until(lambda: str(disaster.get_active_type()) == "None", "acid rain ends", 15)
    mode.set_editor_property("day_seconds", day_seconds)
    check("acid timer cleared", disaster.get_minutes_left(), 0)
    check("damage persists after weather clears", hp(beds[3]), 76.0)

    buildings = subsystem(world, unreal.FarmBuildingSubsystem)
    site, nearby = shelter_site(buildings, beds)
    shelter = pc.build_at(site, "Shelter")
    check("new shelter ready", hp(shelter), 100.0)
    nearby_before = hp(nearby)
    check("in shelter radius", disaster.get_damage_multiplier(nearby, "Sandstorm"), 0.0)
    check("sandstorm", disaster.trigger("Sandstorm", 20), True)
    check("shelter blocks sand", hp(nearby), nearby_before)
    check("shelter itself damaged", hp(shelter), 82.0)
    check("greenhouse sand reduction", hp(beds[1]), 91.0)
    disaster.end_disaster()
    original_growth = beds[0].get_growth_speed_multiplier()
    check("radiation", disaster.trigger("Radiation", 40), True)
    check("dry crop still waits", beds[0].needs_water(), True)
    check("no growth penalty", beds[0].get_growth_speed_multiplier(), original_growth)
    ui.command("Defense")
    yield from screenshot(ui, "radiation")
    disaster.end_disaster()
    check("water requirement persists", beds[0].needs_water(), True)
    check("still below victory threshold", str(state.get_editor_property("result")), "None")
    check("leave active hazard for teardown", disaster.trigger("AcidRain", 60), True)
    yield from stop()

    world, pc, _, mode = yield from start()
    disaster = subsystem(world, unreal.FarmDisasterSubsystem)
    check("new session hazards", str(disaster.get_active_type()), "None")
    check("new beds intact", [disaster.get_durability(b) for b in actors(world, unreal.PlantBed)], [100.0]*6)
    check("one station after restart", len(actors(world, unreal.TradeStation)), 1)
    ui = pc.get_editor_property("terminal")
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    bed = next(b for b in actors(world, unreal.PlantBed) if b.get_editor_property("bed_id") == 4)
    pump = actors(world, unreal.HandPump)[0]
    tank = pump.get_current_water()
    pack = pc.get_expedition_loadout()
    check("materials reset", pack.get_carry_quantity("Materials"), 12)
    before = pack.get_carry_quantity("Water")
    pc.select_farm_actor(bed)
    ui.command("TestClick_Irrigate")
    check("one watering", pack.get_carry_quantity("Water"), before-1)
    ui.command("Irrigate")
    check("extra watering not charged", pack.get_carry_quantity("Water"), before-1)
    check("warehouse water unchanged", stock.get_quantity("Water"), 0)
    check("pump water stays independent", pump.get_current_water(), tank)
    yield from stop()


def tick(_dt):
    if flow.gi_running:
        return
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
    unreal.log(f"AshFarm M12 Main PIE {report['result']} ({output})")
    if os.environ.get("ASHFARM_M12_QUIT") == "1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop the current PIE before starting M11/M12 verification")
flow = exercise()
handle = unreal.register_slate_post_tick_callback(tick)
