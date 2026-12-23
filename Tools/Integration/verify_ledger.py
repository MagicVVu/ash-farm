"""Capture the farm ledger on Main in a fresh, rendered PIE session.

Run through ASHFARM_INTEGRATION_SUITES=Ledger. Camera offsets, construction,
trades and crop changes live only in the temporary play world.
"""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
# Same Slate tick, fresh capture check, input and PIE helpers as the trade suite.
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
    beds = sorted(actors(world, unreal.PlantBed), key=lambda item: item.get_editor_property("bed_id"))
    bed = next((item for item in beds if not item.get_editor_property("current_plant")), None)
    if bed is None:
        # Both farm layouts can start fully planted. Harvest one plot in PIE
        # before taking the stock baseline for planting and irrigation.
        bed = beds[0]
        if not bed.get_editor_property("current_plant").is_mature():
            bed.apply_water(80)
            bed.set_editor_property("debug_growth_seconds", 10000)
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
                                      funds=pc.player_state.get_balance(), reserve=pump.get_current_water(),
                                      moisture=bed.get_moisture(), station=readout)
        check(name + " all stock counted", sum(counts.values()), used)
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
    moisture = bed.get_moisture()
    click("Irrigate")
    check("well waters bed", bed.get_moisture() > moisture and pump.get_current_water() < reserve, True)
    yield from capture("Crop", "Inspect")
    click("Build")
    yield from capture("Build", "Build")
    click("Upgrade")
    check("greenhouse paid once", inventory.get_quantity("Wood"), opening["items"]["Wood"] - 3)
    close()
    yield from frame(bed.get_actor_location(), (-2230, -1530, 1770))
    yield from capture("Greenhouse", "None")

    site, _ = shelter_site(subsystem(world, unreal.FarmBuildingSubsystem), beds)
    yield from frame(site, (-1070, -820, 895))
    timber = inventory.get_quantity("Wood")
    buildings = len(actors(world, unreal.FarmBuilding))
    click("Build")
    click("Place")
    yield from frames(3)
    point_cursor(pc, site)
    yield from capture("ShelterPreview", "None")
    yield from input_action(pc, "FarmContext")
    check("preview leaves timber untouched", inventory.get_quantity("Wood"), timber)
    check("cancel leaves site clear", len(actors(world, unreal.FarmBuilding)), buildings)
    yield from frame(overview, (-6150, 5900, 7600))
    yield from capture("FarmReverse", "None")
    click("Trade")
    yield from capture("Trade", "Trade")
    click("Lot3")
    before = snapshot("before_trade")
    click("Buy_Water")
    after = snapshot("after_trade")
    check("three sealed water cans", after["items"]["Water"], before["items"].get("Water", 0) + 3)
    check("water paid from player balance", after["funds"], before["funds"] - 12)
    check("trade increases used capacity", after["used"], before["used"] + 3)
    check("purchase leaves well unchanged", after["reserve"], before["reserve"])
    yield from capture("Purchase", "Trade")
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
    yield from stop()


exec(support[support.index("def tick(_dt):"):].replace("M12", "LEDGER"))
