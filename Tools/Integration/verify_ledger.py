"""Capture the farm ledger on Main in a fresh, rendered PIE session.

Run through ASHFARM_INTEGRATION_SUITES=Ledger. Camera offsets, construction,
pack transfers and crop changes live only in the temporary play world.
"""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
# Same Slate tick, fresh capture check, input and PIE helpers as the facility suite.
support = (root / "Tools/M12/verify_main.py").read_text(encoding="utf-8-sig")
exec(support.split("\ndef exercise():", 1)[0])
output = root / "Saved/Integration/Ledger"
report["ledger"] = {}
report["actions"] = []


def exercise():
    check("Main loaded", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    cam = pawn.get_component_by_class(unreal.CameraComponent)
    pump, = actors(world, unreal.HandPump)
    warehouse, = actors(world, unreal.AshFarmWarehouse)
    inventory = warehouse.get_inventory()
    pack = pc.get_expedition_loadout()
    beds = sorted(actors(world, unreal.PlantBed), key=lambda item: item.get_editor_property("bed_id"))
    # The opening carrot is halfway grown in either layout.
    bed = beds[0]
    check("opening crop", str(bed.get_editor_property("current_plant").get_editor_property("crop_row")), "Carrot")
    bed.set_editor_property("debug_growth_seconds", 10000)
    check("last starter watering", bed.water_from_pack(), True)
    bed.debug_advance_growth()
    check("free starter bed", bed.harvest_to_warehouse(), True)
    report["bed"] = bed.get_editor_property("bed_id")
    report["viewport"] = list(pc.get_viewport_size())

    def click(action):
        tag = "TestInventoryClick" if action == "Stock" else "TestClick_" + action
        report["actions"].append(tag)
        ui.command(tag)

    def close():
        click("Close")
        check("return to farm", str(ui.get_page()), "None")

    def capture(name, page):
        check(name + " page", str(ui.get_page()), page)
        yield from screenshot(ui, name)
        unreal.log("LEDGER " + name)

    def snapshot(name):
        rows = inventory.get_entries("None", True)
        counts = {str(row.get_editor_property("resource_id")): row.get_editor_property("quantity")
                  for row in rows}
        used, capacity = inventory.get_used_capacity(), inventory.get_capacity()
        readout = str(warehouse.get_terminal_readout()).strip()
        report["ledger"][name] = dict(items=counts, used=used, capacity=capacity,
                                      bottles=pack.get_carry_quantity("Water"), reserve=pump.get_current_water(),
                                      moisture=bed.get_moisture(), station=readout)
        check(name + " warehouse items counted", sum(counts.values()) - counts["Materials"], used)
        check(name + " single material tally", pack.get_carry_quantity("Materials"), counts["Materials"])
        check(name + " single construction resource", "Wood" in counts or "Scrap" in counts, False)
        check(name + " storage balance", used + inventory.get_free_capacity(), capacity)
        check(name + " resource lookup", {key: inventory.get_quantity(key) for key in counts}, counts)
        check(name + " station display", f"{used}/{capacity}" in "".join(readout.split()), True)
        return report["ledger"][name]

    def frame(aim, offset):
        # Move the farm camera only. Neither the player nor the inspected actor is teleported.
        eye = aim + unreal.Vector(*offset)
        cam.set_absolute(True, True, False)
        cam.set_world_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, aim), False, True)
        cam.set_field_of_view(68.0)
        yield from frames(15)

    def inspect(target, name, offset):
        center, extent = target.get_actor_bounds(True)
        yield from frame(center, offset)
        # Use the M07 viewport click for visible geometry. In an unfocused editor
        # the OS cursor can be unavailable, so record any controller selections.
        for fraction in (0.3, 0, -0.35, 0.8):
            if not point_cursor(pc, center + unreal.Vector(0, 0, extent.z*fraction)):
                continue
            hit = pc.trace_farm_actor()
            if hit and target.get_path_name() + "." in hit.export_text():
                report["actions"].append("FarmSelect " + name)
                yield from input_action(pc, "FarmSelect")
                break
        else:
            report["actions"].append("SelectFarmActor " + name)
            pc.select_farm_actor(target)
        check(name + " selected", pc.get_selected_farm_actor() == target, True)
        check(name + " inspector", str(ui.get_page()), "Inspect")

    yield from frames(25)
    yield from capture("MainHUD", "None")
    opening = snapshot("opening")
    overview = unreal.Vector(-2400, 0, 240)
    yield from frame(overview, (-9200, -2150, 6400))
    yield from capture("FarmOverview", "None")

    yield from inspect(pump, "well", (-390, 285, 295))
    click("Press")
    reserve = pump.get_current_water()
    check("pump increases well reserve", reserve > opening["reserve"], True)
    check("well does not fill storage", inventory.get_quantity("Water"), opening["items"].get("Water", 0))
    yield from capture("Well", "Inspect")
    close()

    yield from inspect(bed, "bed", (-1805, -1160, 1490))
    yield from capture("Bed", "Inspect")
    click("Carrot")
    check("one carrot seed planted", inventory.get_quantity("Seed_Carrot"), opening["items"]["Seed_Carrot"] - 1)
    check("bed planted", str(bed.get_editor_property("current_plant").get_editor_property("crop_row")), "Carrot")
    yield from frames(4)
    check("planting starts dry", bed.needs_water(), True)
    moisture = bed.get_moisture()
    click("Irrigate")
    check("bottle waters bed", bed.get_moisture() > moisture, True)
    check("one bottle spent", pack.get_carry_quantity("Water"), opening["bottles"] - 1)
    check("no well debit", pump.get_current_water(), reserve)
    check("no extra watering", bed.water_from_pack(), False)
    yield from capture("Crop", "Inspect")
    click("Build")
    yield from capture("Build", "Build")
    click("Upgrade")
    check("greenhouse paid once", inventory.get_quantity("Materials"), opening["items"]["Materials"] - 3)
    close()
    yield from frame(bed.get_actor_location(), (-2230, -1530, 1770))
    yield from capture("Greenhouse", "None")

    site, _ = shelter_site(subsystem(world, unreal.FarmBuildingSubsystem), beds)
    yield from frame(site, (-1070, -820, 895))
    materials = inventory.get_quantity("Materials")
    buildings = len(actors(world, unreal.FarmBuilding))
    click("Build")
    click("Place")
    yield from frames(3)
    point_cursor(pc, site)
    yield from capture("ShelterPreview", "None")
    yield from input_action(pc, "FarmContext")
    check("preview leaves materials untouched", inventory.get_quantity("Materials"), materials)
    check("cancel leaves site clear", len(actors(world, unreal.FarmBuilding)), buildings)
    yield from frame(overview, (-6150, 5900, 7600))
    yield from capture("FarmReverse", "None")
    station, = actors(world, unreal.TradeStation)
    check("no water generation", station.request_seed("Water"), False)
    check("no free lab seed", station.request_seed("Seed_Corn"), False)
    check("no surplus seed", station.request_seed("Seed_Carrot"), False)
    inventory.remove_resource("Seed_Carrot", inventory.get_quantity("Seed_Carrot"))
    check("radio selection", pc.select_farm_actor(station), True)
    yield from capture("SeedRadio", "Stock")
    before = snapshot("before_replacement")
    click("RequestCarrot")
    after = snapshot("after_replacement")
    check("replacement seed", after["items"]["Seed_Carrot"], 1)
    check("replacement needs one slot", after["used"], before["used"] + 1)
    check("replacement leaves materials unchanged", after["items"]["Materials"], materials)
    check("no second replacement", station.request_seed("Seed_Carrot"), False)
    yield from capture("Replacement", "Stock")
    click("All")
    close()

    click("Stock")
    yield from capture("Warehouse", "Stock")
    click("Seed")
    yield from capture("Seeds", "Stock")
    click("Water")
    yield from capture("Water", "Stock")
    click("Food")
    yield from capture("Food", "Stock")
    foods = sorted(str(row.get_editor_property("resource_id")) for row in inventory.get_entries("Food", True))
    check("food in ledger", foods, ["Food_Apple", "Food_Bread", "Food_Crackers", "Food_Rice"])
    click("All")
    close()
    for name, action in (("Crew", "Crew"), ("Hazards", "Defense"),
                         ("Fauna", "Wildlife"), ("Help", "Help")):
        click(action)
        yield from capture(name, action)
        if action == "Wildlife":
            click("FieldBeasts")
            yield from capture("Mutants", action)
        close()
    check("menus leave stock untouched", snapshot("closing")["items"], after["items"])

    # A crop taken from storage and one picked directly enter the same pack.
    carrots = pack.get_carry_quantity("Crop_Carrot")
    click("Stock")
    click("Harvest")
    click("Pack_Crop_Carrot")
    check("warehouse crop packed", pack.get_carry_quantity("Crop_Carrot"), carrots + 1)
    check("one removed from storage", inventory.get_quantity("Crop_Carrot"), 2)
    close()
    check("return to bed", pc.select_farm_actor(bed), True)
    bed.debug_advance_growth()
    check("dry at halfway", bed.needs_water(), True)
    check("no early harvest", bed.harvest_to_hand(), False)
    pc.select_farm_actor(bed)
    click("Irrigate")
    check("two bottles per fresh crop", pack.get_carry_quantity("Water"), opening["bottles"] - 2)
    bed.debug_advance_growth()
    yield from frames(6)
    click("Collect")
    check("winning crop in hand", [str(pack.get_held_item()), pack.get_held_count()], ["Crop_Carrot", 3])
    check("win threshold crossed", state.get_editor_property("harvested"), 6)
    yield from frames(12)
    check("no premature summary", str(state.get_editor_property("result")), "None")
    yield from capture("HarvestInHand", "Inspect")
    click("UseHeld")
    check("eat one portion", pack.get_held_count(), 2)
    yield from frames(3)
    check("no summary after one portion", str(state.get_editor_property("result")), "None")
    click("PackHeld")
    check("winning crop stowed", pack.get_held_count(), 0)
    check("two portions stowed alongside warehouse carrot", pack.get_carry_quantity("Crop_Carrot"), carrots + 3)
    yield from until(lambda: str(ui.get_page()) == "Summary", "deferred summary", 6)
    check("resolved after stowing", str(state.get_editor_property("result")), "Recovered")
    yield from capture("Summary", "Summary")
    yield from stop()


exec(support[support.index("def tick(_dt):"):].replace("M12", "LEDGER"))
