"""Run in a dedicated rendered UE editor with Main loaded."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/SeedLab"


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    world, pc, _, mode = yield from start()
    state = unreal.GameplayStatics.get_game_state(world)
    ui = pc.get_editor_property("terminal")
    mode.speed(1)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 180)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    yield from input_action(pc, "FarmExploreView")
    yield from frames(32)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    pawn.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    state.set_editor_property("minute", 695)
    fields = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    beds = [b for b in fields if not b.get_editor_property("current_plant")]
    # Main starts with all six fields planted. Harvest only the standard crops in
    # this PIE fixture so potato, corn and beet yield and sale checks still start at zero.
    for bed in fields:
        if len(beds) >= 3:
            break
        plant = bed.get_editor_property("current_plant")
        if not plant or str(plant.get_editor_property("crop_row")) not in ("Carrot", "Cabbage"):
            continue
        bed.apply_water(80)
        bed.set_editor_property("debug_growth_seconds", 10000)
        bed.debug_advance_growth()
        check("prepare field " + str(bed.get_editor_property("bed_id")), bed.harvest_to_warehouse(), True)
        beds.append(bed)
    check("three empty research plots", len(beds) >= 3, True)
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    # Check live offers first. A merge can leave DT_TradeItems older than the CSV,
    # causing a missing button to look like a failed sale later in the run.
    market = next(m for m in unreal.ObjectIterator(unreal.TradeSubsystem) if m.get_outer() == world)
    prices = {str(q.get_editor_property("resource_id")): q.get_editor_property("sell_price")
              for q in market.get_offers()}
    for item, price in (("Crop_Potato", 11), ("Crop_Corn", 17), ("Crop_Beet", 19)):
        check("trade quote " + item, prices.get(item), price)
    labs = actors(world, unreal.SeedLab)
    check("stations", len(labs), 5)
    desk, hatch, a, b, c = [min(labs, key=lambda lab: abs(lab.get_actor_location().x-x))
                            for x in ((-7650, -7230, -7600, 4490, 4300) if any(l.get_actor_location().x < -7550 for l in labs)
                                      else (-3100, -2680, -7500, 4230, 4300))]
    offset = desk.get_actor_location()-unreal.Vector(-3100, 985, -22)

    def view(eye, aim, local=True):
        delta = offset if local else unreal.Vector(0, 0, 0)
        p = unreal.Vector(*eye)+delta
        pawn.set_actor_location(p-unreal.Vector(0, 0, 68), False, True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(p, unreal.Vector(*aim)+delta), False, True)
        yield from frames(23)

    def photo(name, hud=False):
        if not hud:
            ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
        yield from frames(13)
        ui.command("Capture")
        (root / "Saved/Greyline.png").replace(output / (name+".png"))
        ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        report["screenshots"].append(name)
        unreal.log("SEEDLAB " + name)

    def use(actor):
        yield from input_action(pc, "FarmInteract")
        check("E selected "+actor.get_name(), pc.get_selected_farm_actor() == actor, True)
        check("research page", str(ui.get_page()), "SeedLab")

    yield from view((-1650, 1450, 263), (-3100, 800, 124))
    yield from photo("Exterior")
    yield from view((-2750, 702, 148), (-3190, 827, 89))
    yield from photo("Inside")
    for i, (site, row) in enumerate(zip([a, b, c], ["Potato", "Corn", "Beet"])):
        seed = "Seed_"+row
        check("locked "+row, stock.get_quantity(seed), 0)
        pos = site.get_actor_location()
        yield from view((pos.x+193, pos.y, pos.z+160), (pos.x, pos.y, pos.z+60), False)
        yield from photo(row, True)
        yield from use(site)
        ui.command("TestClick_RecoverSample")
        check("carried "+row, desk.get_recovery_stage(i), 1)
        ui.command("Close")
        yield from view((-2480, 430, 120), (-2680, 430, 105))
        yield from use(hatch)
        ui.command("TestClick_Deposit_"+row)
        check("submitted "+row, desk.get_recovery_stage(i), 2)
        ui.command("Close")
        yield from view((-2930, 888, 143), (-3100, 985, 87))
        yield from use(desk)
        if i == 0:
            cap = stock.get_capacity()
            stock.set_capacity(stock.get_used_capacity()+2)
            ui.command("TestClick_Identify_"+row)
            check("no partial", [desk.get_recovery_stage(i), stock.get_quantity(seed)], [2, 0])
            stock.set_capacity(cap)
            yield from photo("Archive", True)
        yield from frames(4)
        ui.command("TestClick_Identify_"+row)
        ui.command("Identify_"+row)
        check("single award "+row, [desk.get_recovery_stage(i), stock.get_quantity(seed)], [3, 3])
        ui.command("Close")
    yield from view((-2770, 736, 174), (-3250, 1080, 84))
    yield from photo("Recovered")
    for i, row in enumerate(["Potato", "Corn", "Beet"]):
        bed = beds[i]
        bed.apply_water(60)
        pc.select_farm_actor(bed)
        yield from frames(5)
        ui.command("TestClick_"+row)
        check("sow "+row, stock.get_quantity("Seed_"+row), 2)
        bed.set_editor_property("debug_growth_seconds", 10000)
        bed.debug_advance_growth()
        check("mature "+row, bed.get_editor_property("current_plant").is_mature(), True)
        ui.command("Close")
    yield from view((-1350, 1210, 645), (0, 1060, 85), False)
    yield from photo("Harvest")
    for i, row in enumerate(["Potato", "Corn", "Beet"]):
        pc.select_farm_actor(beds[i])
        yield from frames(5)
        ui.command("TestClick_Collect")
        check("yield "+row, stock.get_quantity("Crop_"+row), [3, 4, 3][i])
        ui.command("Close")
    station = actors(world, unreal.TradeStation)[0]
    check("select trade station", pc.select_farm_actor(station), True)
    yield from frames(4)
    check("trade page", str(ui.get_page()), "Trade")
    for row, amount in [("Potato", 3), ("Corn", 4), ("Beet", 3)]:
        before = pc.player_state.get_balance()
        ui.command("TestClick_Sell_Crop_"+row)
        yield from frames(3)
        check("sale "+row, stock.get_quantity("Crop_"+row), amount-1)
        check("sale revenue " + row, pc.player_state.get_balance()-before, prices["Crop_"+row])
    ui.command("Close")
    yield from view((-2930, 888, 143), (-3100, 985, 87))
    yield from use(desk)
    stock.remove_resource("Seed_Potato", 2)
    yield from frames(8)
    ui.command("TestClick_Reserve_Potato")
    ui.command("Reserve_Potato")
    check("reserve once", stock.get_quantity("Seed_Potato"), 1)
    ui.command("Close")
    yield from view((-1810, 1320, 178), (-3100, 790, 118))
    yield from photo("Facade")
    state.set_editor_property("minute", 1300)
    yield from view((-1650, 1450, 263), (-3100, 800, 124))
    yield from photo("Night")
    yield from view((-2350, 700, 161), (-3090, 700, 134))
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
    yield from frames(40)
    for _ in range(270):
        if pawn.get_actor_location().x < -2960+offset.x:
            break
        pawn.add_movement_input(unreal.Vector(-1, 0, 0), 1, True)
        yield
    report["walk_end"] = str(pawn.get_actor_location())
    check("walk up ramp", pawn.get_actor_location().x < -2960+offset.x, True)
    yield from stop()


exec(look[look.index("def tick(_dt):"):])
