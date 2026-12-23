"""Main PIE with a live mixer. Verify farming, cabinets, hand use and backpack actions."""
from pathlib import Path

import unreal


root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/ItemAudio"


def exercise():
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    game = unreal.GameplayStatics
    state = game.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 150)
    foley, = [s for s in unreal.ObjectIterator(unreal.AshFarmFoley) if s.get_outer() == world]
    yield from until(foley.is_ready, "load foley bank", 30)
    for actor in actors(world, unreal.Actor):
        if actor.get_class().get_name() in ("CityInfectedDirector", "CitySiegeDirector", "NightWatch"):
            actor.set_actor_tick_enabled(False)
    pawn = game.get_player_pawn(world, 0)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    kit = pc.get_expedition_loadout()
    ui = pc.get_editor_property("terminal")
    count = foley.get_play_count
    bed = min(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    for cue in ("PickCarrot", "PickCabbage", "SowCarrot", "WaterCrop", "PickWater", "DrinkWater",
                "UseWood", "PackItem", "SeedRadio", "SeedCarrot"):
        check("no sound from startup " + cue, count(cue), 0)
    station, = actors(world, unreal.TradeStation)
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    stock.remove_resource("Seed_Carrot", stock.get_quantity("Seed_Carrot"))
    check("radio supplies one replacement", station.request_seed("Seed_Carrot"), True)
    check("radio confirmed once", count("SeedRadio"), 1)
    check("no duplicate seed", station.request_seed("Seed_Carrot"), False)
    check("rejected radio request silent", count("SeedRadio"), 1)
    check("one seed packet", count("SeedCarrot"), 1)

    # Advance only the growth clock. Use the real buttons to spend a bottle,
    # transfer produce to the hand and plant a fresh crop.
    bed.set_editor_property("debug_growth_seconds", 10000.)
    bed.debug_advance_growth()
    crop = str(bed.get_editor_property("current_plant").get_editor_property("crop_row"))
    check("starter needs a bottle", bed.needs_water(), True)
    check("inspect plot", pc.select_farm_actor(bed), True)
    yield from frames(8)
    bottles = kit.get_carry_quantity("Water")
    ui.command("TestClick_Irrigate")
    check("bottle spent", kit.get_carry_quantity("Water"), bottles - 1)
    check("pour, not drink", [count("WaterCrop"), count("DrinkWater")], [1, 0])
    ui.command("Irrigate")
    check("rejected watering silent", count("WaterCrop"), 1)
    bed.debug_advance_growth()
    yield from frames(8)
    ui.command("TestClick_Collect")
    check("harvest to hand", str(kit.get_held_item()), "Crop_" + crop)
    check("harvest heard once", count("Pick" + crop), 1)
    check("taste harvest", kit.press_slot(0), True)
    check("bite", count("Eat" + crop), 1)
    check("pack remainder", kit.press_slot(1), True)
    check("packing harvested crop", count("Pick" + crop), 2)
    check("one pack rustle", count("PackItem"), 1)
    yield from frames(8)
    ui.command("TestClick_Carrot")
    check("plant one seed", count("SowCarrot"), 1)
    ui.command("Carrot")
    check("occupied plot silent", count("SowCarrot"), 1)
    yield from frames(8)
    ui.command("TestClick_Upgrade")
    check("build greenhouse", count("UseWood"), 1)
    ui.command("Close")
    # Let Slate return focus and the shoulder camera settle after the last
    # plot command. Fixed editor frame counts vary on a cold Main load.
    yield from input_action(pc, "FarmExploreView")
    ready = game.get_time_seconds(world) + .6
    yield from until(lambda: game.get_time_seconds(world) >= ready, "shoulder camera")

    half = pawn.capsule_component.get_scaled_capsule_half_height()
    vec = unreal.Vector
    yield from input_action(pc, "FarmFirstPersonView")
    yield from frames(20)
    check("first person", pc.is_first_person(), True)

    def aim(at):
        eye = pawn.get_actor_location() + vec(0, 0, 68)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, at), False, True)
        yield from frames(8)

    def interact(cue):
        prior = foley.get_play_count(cue)
        yield from input_action(pc, "FarmInteract")
        end = game.get_time_seconds(world) + .5
        yield from until(lambda: game.get_time_seconds(world) >= end, "hinge and latch", 15)
        check("once " + cue, foley.get_play_count(cue), prior + 1)

    def collect(kind, feet, face, tray, item, pickup):
        move.stop_movement_immediately()
        pawn.set_actor_location(vec(*feet) + vec(0, 0, half + 2), False, True)
        yield from frames(18)
        yield from aim(vec(*face))
        before = foley.get_play_count(pickup)
        check("no ambient " + kind, foley.get_play_count(kind + "Open"), 0)
        yield from interact(kind + "Open")
        check("no pickup when opening " + kind, foley.get_play_count(pickup), before)
        obj, = [a for a in game.get_all_actors_with_tag(world, "CitySupply")
                if a.actor_has_tag(item) and (a.get_actor_location() - vec(*tray)).length() < 6.]
        yield from aim(obj.get_actor_bounds(False)[0])
        carried = kit.get_carry_quantity(item)
        yield from interact(pickup)
        if item in ("Water", "Food_Apple"):
            check(item + " held", str(kit.get_held_item()), item)
            check(item + " waiting for pack", kit.get_carry_quantity(item), carried)
            packed = count("PackItem")
            yield from input_action(pc, "FarmGear2")
            check(item + " hand cleared", kit.get_held_count(), 0)
            check(item + " packed", kit.get_carry_quantity(item), carried + 1)
            check(item + " pack sound", count(pickup), before + 2)
            check(item + " rustle", count("PackItem"), packed + 1)
        after_pickup = count(pickup)
        yield from aim(vec(*face))
        yield from interact(kind + "Close")
        check("no duplicate on close " + kind, count(pickup), after_pickup)

    yield from collect("Drawer", (1927,1472,12), (2006.5,1472,84), (1987.5,1472,74.1),
                       "Food_Apple", "PickApple")
    yield from collect("Locker", (7401.99,-1098.5,14), (7401.99,-983.5,126), (7401.99,-996.5,111),
                       "Water", "PickWater")
    yield from collect("Cabinet", (2040,-940,16), (1939,-940,117), (1952,-940,102),
                       "Medkit", "PickMedkit")
    for item, meter, cue in (("Food_Apple", "hunger", "EatApple"), ("Water", "thirst", "DrinkWater")):
        carried = kit.get_carry_quantity(item)
        before = count(cue)
        check(item + " in pack", carried > 0, True)
        kit.set_editor_property(meter, 100., notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)
        check(item + " rejected when full", kit.consume_provision(item), False)
        check(item + " full silent", count(cue), before)
        kit.set_editor_property(meter, 40., notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)
        check(item + " consumed", kit.consume_provision(item), True)
        check(item + " audible", count(cue), before + 1)
        check(item + " removed", kit.get_carry_quantity(item), carried - 1)
        if item == "Food_Apple":
            for n in range(carried - 1):
                kit.set_editor_property(meter, 40., notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)
                check(f"use starter apple {n+1}", kit.consume_provision(item), True)
            check(item + " empty", kit.get_carry_quantity(item), 0)
            before = count(cue)
            check(item + " empty rejected", kit.consume_provision(item), False)
            check(item + " empty silent", count(cue), before)
        yield from frames(12)
    check("damage before healing", kit.take_hit(25., None), True)
    yield from input_action(pc, "FarmHeal")
    check("bandage once", foley.get_play_count("UseMedkit"), 1)
    check("healed", kit.get_health(), 100.)
    yield from stop()


exec(look[look.index("def tick(_dt):"):].replace("ASHFARM_LOOK", "ITEM_AUDIO"))
