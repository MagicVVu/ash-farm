"""Verify bottled water, growth milestones, and hand harvest in a temporary Main world."""
from pathlib import Path
import struct
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/Watering"


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    # Count actual bottles within walking distance of the farm, excluding extra
    # caches, upstairs rooms and the starting inventory.
    bottles = {}
    gates = {"south": (-9110, 0), "north": (4930, 650)}
    near_gate = dict.fromkeys(gates, 0)
    for name, marker in (("Supplies", b"AFD1"), ("Furniture", b"AFF1")):
        data = (root / "Content/0_/Glazing" / (name + ".bin")).read_bytes()
        check(name + " data format", data[:4] == marker, True)
        points = [(x, y, qty) for x, y, _, _, kind, qty, _ in struct.iter_unpack("<4fBBH", data[8:])
                  if kind == 0 and qty]
        bottles[name] = sum(qty for x, y, qty in points if math.hypot(x, y) <= 10000)
        for gate, (gx, gy) in gates.items():
            near_gate[gate] += sum(qty for x, y, qty in points if math.hypot(x-gx, y-gy) <= 5000)
    report["water_within_100m"] = bottles
    report["water_within_50m_of_gate"] = near_gate
    check("at least two full six-bed cycles nearby", sum(bottles.values()) >= 24, True)
    for gate, count in near_gate.items():
        check(gate + " gate supplies one cycle and drinking water", count >= 13, True)

    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 120)
    ui = pc.get_editor_property("terminal")
    kit = pc.get_expedition_loadout()
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    pump, = actors(world, unreal.HandPump)
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    check("six fields", len(beds), 6)
    check("opening bottles", kit.get_carry_quantity("Water"), 6)

    def plant(bed):
        return bed.get_editor_property("current_plant")

    def advance(bed, seconds=10000):
        bed.set_editor_property("debug_growth_seconds", seconds)
        bed.debug_advance_growth()

    def photo(name):
        yield from frames(12)
        ui.command("Capture")
        (root / "Saved/Greyline.png").replace(output / (name + ".png"))
        report["screenshots"].append(name + ".png")

    for bed in beds:
        advance(bed)
        check("starter waits at halfway", plant(bed).get_progress(), .5)
        check("first watering complete", bed.get_waterings(), 1)
        check("second watering required", bed.needs_water(), True)
    bed = beds[0]
    pump.press_pump()
    reserve = pump.get_current_water()
    check("well cannot skip a bottle", pump.water_bed(bed, 25), 0.)
    check("well does not debit a rejected transfer", pump.get_current_water(), reserve)
    check("unmetered irrigation rejected", bed.apply_water(100), 0.)
    check("select a dry field", pc.select_farm_actor(bed), True)
    yield from photo("NeedsWater")
    ui.command("TestClick_Irrigate")
    check("one watering costs one bottle", kit.get_carry_quantity("Water"), 5)
    check("other plots unchanged", all(b.needs_water() for b in beds[1:]), True)
    check("no double spend", bed.water_from_pack(), False)
    yield from photo("Watered")
    ui.command("Close")
    for other in beds[1:]:
        check("water each remaining field", other.water_from_pack(), True)
    check("one bottle per field", kit.get_carry_quantity("Water"), 0)
    for other in beds:
        advance(other)
        check("ripe", plant(other).is_mature(), True)
        check("no water after maturity", other.needs_water(), False)
    check("crop stays on field if hand occupied", kit.take_in_hand("Food_Apple", 1), True)
    check("occupied hand refuses harvest", bed.harvest_to_hand(), False)
    check("no crop lost", plant(bed).is_mature(), True)
    check("pack apple", kit.press_slot(1), True)

    # Look down at the near edge of the first plot. Use the same field trace
    # and interact input as a player, without selecting a distant bed.
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    yield from input_action(pc, "FarmFirstPersonView")
    yield from frames(18)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    center = bed.get_actor_location()
    side = 1 if center.y > 0 else -1
    pawn.set_actor_location(center + unreal.Vector(260, -side * 840, 110), False, True)
    yield from frames(26)
    eye = pawn.get_actor_location() + unreal.Vector(0, 0, 68)
    aim = center + unreal.Vector(260, -side * 570, 46)
    boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, aim), False, True)
    yield from frames(15)
    hit = pc.trace_farm_actor()
    check("aim at ripe plants", bool(hit and bed.get_path_name() + "." in hit.export_text()), True)
    crop = str(plant(bed).get_editor_property("crop_row"))
    item = "Crop_" + crop
    amount = {"Carrot": 3, "Cabbage": 2}[crop]
    packed = kit.get_carry_quantity(item)
    before = stock.get_quantity(item)
    yield from input_action(pc, "FarmInteract")
    check("full harvest held", [str(kit.get_held_item()), kit.get_held_count()], [item, amount])
    check("no automatic warehouse transfer", stock.get_quantity(item), before)
    check("cannot harvest twice", bed.harvest_to_hand(), False)
    yield from photo("HarvestInHand")
    seeds = stock.get_quantity("Seed_" + crop)
    yield from input_action(pc, "FarmInteract")
    check("repeat interaction keeps the crop in hand", kit.get_held_count(), amount)
    check("repeat interaction does not spend a seed", stock.get_quantity("Seed_" + crop), seeds)
    check("empty bed stays clear", plant(bed) is None, True)
    ui.command("Close")
    kit.set_editor_property("hunger", 52., notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)
    check("A eats one", kit.press_slot(0), True)
    check("food restores hunger", kit.get_hunger() > 52., True)
    check("remaining portions", kit.get_held_count(), amount - 1)
    check("B packs the remainder", kit.press_slot(1), True)
    check("backpack receives remainder", kit.get_carry_quantity(item), packed + amount - 1)
    check("free hand", kit.get_held_count(), 0)

    check("replant", bed.plant_seed("Carrot"), True)
    check("new seed gets no starter water", bed.get_waterings(), 0)
    check("no bottles", bed.water_from_pack(), False)
    advance(bed)
    check("dry plant does not advance or die", plant(bed).get_progress(), 0.)
    check("collect two bottles", kit.take_in_hand("Water", 2), True)
    check("must pack water first", bed.water_from_pack(), False)
    check("pack two bottles", kit.press_slot(1), True)
    check("water seedling", bed.water_from_pack(), True)
    bed.set_soil_fertility(0.)
    advance(bed, 15)
    check("growth without fertility maintenance", plant(bed).get_progress(), .25)
    check("must wait for second watering", bed.water_from_pack(), False)
    check("bottle retained", kit.get_carry_quantity("Water"), 1)
    advance(bed)
    advance(bed)
    check("dry halfway crop waits", plant(bed).get_progress(), .5)
    buildings = next(b for b in unreal.ObjectIterator(unreal.FarmBuildingSubsystem) if b.get_outer() == world)
    materials = kit.get_carry_quantity("Materials")
    check("install greenhouse", buildings.install_greenhouse(bed), True)
    check("greenhouse construction cost", kit.get_carry_quantity("Materials"), materials - 3)
    check("greenhouse speed", bed.get_growth_speed_multiplier(), 1.25)
    advance(bed)
    check("greenhouse still needs water", plant(bed).get_progress(), .5)
    check("second bottle", bed.water_from_pack(), True)
    check("both bottles used", kit.get_carry_quantity("Water"), 0)
    advance(bed, 24)
    check("second harvest ready", plant(bed).is_mature(), True)
    check("second crop collected", bed.harvest_to_hand(), True)
    yield from frames(3)
    check("season waits for the player to empty their hand", str(state.get_editor_property("result")), "None")
    check("second harvest is held", kit.get_held_count(), 3)
    check("pack second harvest", kit.press_slot(1), True)
    yield from frames(3)
    check("season completes after stowing", str(state.get_editor_property("result")), "Recovered")
    yield from stop()


exec(look[look.index("def tick(_dt):"):])
