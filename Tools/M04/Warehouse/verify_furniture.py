"""Rendered Main PIE. Set ASHFARM_INTEGRATION_SUITES=Furniture in a dedicated editor."""

from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/Furniture"


def exercise():
    check("Main loaded", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    output.mkdir(parents=True, exist_ok=True)
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 150)
    for actor in actors(world, unreal.Actor):
        if actor.get_class().get_name() in ("CityInfectedDirector", "CitySiegeDirector", "NightWatch"):
            actor.set_actor_tick_enabled(False)
    state.set_editor_property("minute", 732)
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    kit = pc.get_expedition_loadout()
    station, = actors(world, unreal.AshFarmWarehouse)
    stock = station.get_inventory()
    report["opening_stock"] = {str(entry.get_editor_property("resource_id")):
                               entry.get_editor_property("quantity") for entry in stock.get_entries("None", True)}
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    half = pawn.capsule_component.get_scaled_capsule_half_height()
    vec = unreal.Vector
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    yield from frames(25)
    serial = kit.get_shot_serial()

    def photo(name):
        ui.command("Capture")
        (root / "Saved/Greyline.png").replace(output / (name + ".png"))
        report["screenshots"].append(name + ".png")
        unreal.log("FURNITURE_CAPTURE " + name)

    def aim(at):
        eye = pawn.get_actor_location() + vec(0, 0, 68)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, vec(*at)), False, True)
        yield from frames(8)

    def face(feet, at):
        move.stop_movement_immediately()
        pawn.set_actor_location(vec(*feet) + vec(0, 0, half + 2), False, True)
        yield from frames(18)
        yield from aim(at)
        check("standing at " + str(feet),
              move.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING, True)

    def interact():
        yield from input_action(pc, "FarmInteract")
        # Wait for the hinge/slide in game seconds even on a high-refresh viewport.
        end = unreal.GameplayStatics.get_time_seconds(world) + .46
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= end, "furniture animation", 12)
        yield from frames(4)

    def nearby(tag, at, radius=3, resource=None):
        return [a for a in unreal.GameplayStatics.get_all_actors_with_tag(world, tag)
                if (not resource or a.actor_has_tag(resource)) and
                math.dist(a.get_actor_location().to_tuple(), at) < radius]

    def opened_item(at, resource):
        return nearby("CitySupply", at, 6, resource)

    def quantity(resource):
        return kit.get_medkits() if resource == "Medkit" else kit.get_carry_quantity(resource)

    def loot(name, feet, front, base, resource, count=1, door=False, cycle=False):
        yield from face(feet, front)
        tag = "SupplyCabinet" if door else "SupplyDrawer"
        check(name + " loaded", len(nearby(tag, front)), 1)
        before = quantity(resource)
        check(name + " concealed", len(opened_item(base, resource)), 0)
        photo(name + "Closed")
        yield from interact()
        photo(name + "Open")
        check(name + " open without pickup", quantity(resource), before)
        check(name + " exposed", len(opened_item(base, resource)), 1)
        if cycle:
            # Aim at a side of the opening, away from the pickup in the middle.
            edge = (front[0], front[1] + 23, front[2])
            yield from aim(edge)
            yield from interact()
            check(name + " closed again", len(opened_item(base, resource)), 0)
            check(name + " retained", quantity(resource), before)
            yield from aim(front)
            yield from interact()
            check(name + " reopened", len(opened_item(base, resource)), 1)
        item, = opened_item(base, resource)
        center, _ = item.get_actor_bounds(False)
        yield from aim(center.to_tuple())
        yield from interact()
        if resource=="Water" or resource.startswith("Food_"):
            check(name + " in hand", str(kit.get_held_item()), resource)
            check(name + " waits for B",quantity(resource),before)
            if name in ("Locker","Kitchen","Bedside"):
                photo(name+"InHand")
            yield from input_action(pc, "FarmGear2")
        check(name + " collected", quantity(resource), before + count)
        check(name + " removed", len(opened_item(base, resource)), 0)
        photo(name + "Empty")
        # The bottom of the open tray should close this compartment, not
        # open the next one down or trigger the warehouse behind it.
        if name != "Seeds":
            yield from aim(front)
        yield from interact()
        if name == "Seeds":
            trays = station.get_components_by_tag(unreal.StaticMeshComponent, "CarrotSeedDrawerTop")
            check("empty tray catches ray", round(trays[0].get_world_location().x), 2053)
            yield from aim(front)
        yield from interact()
        check(name + " stays empty", len(opened_item(base, resource)), 0)
        check(name + " no duplicate", quantity(resource), before + count)
        check(name + " no unwanted menu", str(ui.get_page()), "None")
        yield from interact()

    bed = (8541.89, -1813.75, 14), (8617.89, -1813.75, 56.7), (8598.89, -1813.75, 42.05)
    crackers = quantity("Food_Crackers")
    yield from loot("Bedside", *bed, "Food_Crackers", cycle=True)
    yield from loot("Locker", (7401.99, -1098.50, 14), (7401.99, -983.50, 126),
                    (7401.99, -996.50, 111), "Water", door=True)
    yield from loot("Seeds", (1925, -2482, 16), (2010, -2482, 96),
                    (1986, -2482, 87), "Seed_Carrot", count=2)
    check("district unloaded", len(nearby("SupplyDrawer", bed[1])), 0)
    prior = stock.get_quantity("Seed_Carrot")
    seeds = quantity("Seed_Carrot")
    check("deposit seeds", pc.deposit_expedition_pack("Seed_Carrot"), True)
    check("seed stock", stock.get_quantity("Seed_Carrot"), prior + seeds)
    check("seed pack empty", kit.get_carry_quantity("Seed_Carrot"), 0)
    yield from loot("Maintenance", (2040, -940, 16), (1939, -940, 117),
                    (1952, -940, 102), "Medkit", door=True)
    yield from loot("Sorting", (1224, -1848, 16), (1144, -1848, 75),
                    (1163, -1848, 61.6), "Food_Crackers")
    yield from loot("Fridge", (1870, 1121, 12), (1985, 1121, 147),
                    (1972, 1121, 132), "Water", door=True, cycle=True)
    yield from loot("Kitchen", (1927, 1472, 12), (2006.5, 1472, 84),
                    (1987.5, 1472, 74.1), "Food_Apple")

    # A deliberately empty lower drawer still moves and closes. Its fixed
    # backing stays in place while the tray travels out and back.
    empty = (2006.5, 1472, 46)
    yield from aim(empty)
    stand, = nearby("SupplyDrawer", empty)
    panels = stand.get_components_by_class(unreal.StaticMeshComponent)
    closed = [c.get_world_location().to_tuple() for c in panels]

    def travel():
        return max(math.dist(pos, c.get_world_location().to_tuple()) for pos, c in zip(closed, panels))

    yield from interact()
    photo("EmptyDrawer")
    check("empty drawer moves", travel() > 30, True)
    check("empty drawer has no item", len(nearby("CitySupply", (1987.5, 1472, 25.6), 8)), 0)
    yield from interact()
    check("empty drawer closes", travel() < .1, True)
    yield from face(*bed[:2])
    check("district reloaded", len(nearby("SupplyDrawer", bed[1])), 1)
    yield from interact()
    photo("BedsideReturn")
    check("district retains pickup", len(opened_item(bed[2], "Food_Crackers")), 0)
    check("no extra servings after return", quantity("Food_Crackers"), crackers + 2)
    # Original dwelling clock is a separate interaction directly over this drawer.
    yield from loot("Clock", (1918, 1775, 12), (1999, 1775, 50),
                    (1980, 1775, 35.1), "Medkit")
    yield from loot("TV", (3406.5, -6047.78, 14), (3406.5, -5971.78, 46.6),
                    (3406.5, -5990.78, 29.7), "Food_Apple")
    yield from loot("Trolley", (-11892.98, 7632.71, 14.31), (-11816.98, 7632.71, 93.34),
                    (-11835.98, 7632.71, 85.87), "Medkit")
    yield from loot("Press", (76063.7, -36373, 12.8), (76117.7, -36373, 99),
                    (76098.7, -36373, 87.8), "Food_Crackers")
    # Kitchen above Brooklyn street level, just below the apple on its counter.
    yield from face((-463.2, 5761, 360), (-463.2, 5668, 405))
    cupboards = nearby("SupplyCabinet", (-463.2, 5668, 405), 28)
    check("kitchen door pair on second floor", len(cupboards), 2)
    cupboard = min(cupboards, key=lambda a: a.get_actor_location().x)
    front = cupboard.get_actor_location()
    yield from aim(front.to_tuple())
    yield from interact()
    photo("Upstairs")
    inside = front - cupboard.get_actor_forward_vector()*13 - vec(0, 0, 15)
    serving, = nearby("CitySupply", inside.to_tuple())
    resource = "Water" if serving.actor_has_tag("Water") else "Food_Rice"
    before = quantity(resource)
    yield from aim(serving.get_actor_bounds(False)[0].to_tuple())
    yield from interact()
    yield from input_action(pc, "FarmGear2")
    check("upper cabinet collected", quantity(resource), before+1)
    yield from face(*bed[:2])
    check("upper cabinet unloaded", len(nearby("SupplyCabinet", front.to_tuple())), 0)
    yield from face((-463.2, 5761, 360), front.to_tuple())
    check("upper cabinet returned", len(nearby("SupplyCabinet", front.to_tuple())), 1)
    check("upper cabinet stays empty", len(nearby("CitySupply", inside.to_tuple())), 0)
    yield from loot("Catalogue", (-7876, 2636, 13), (-7953, 2636, 97),
                    (-7934, 2636, 89.6), "Seed_Carrot")
    yield from loot("Annex", (1208, -2943, 32), (1288.5, -2943, 109),
                    (1269.5, -2943, 103.1), "Medkit")
    check("medkit pouch filled", kit.get_medkits(), 9)
    # Leave the seventh kit in its cabinet, leave the district and come back.
    # The same item should still be there after using one of the six we have.
    cold = (-7827, 2170, 13), (-7927, 2170, 124)
    yield from face(*cold)
    yield from interact()
    base = (-7914, 2170, 109)
    case, = opened_item(base, "Medkit")
    yield from aim(case.get_actor_bounds(False)[0].to_tuple())
    yield from interact()
    check("no overfill", kit.get_medkits(), 9)
    check("full pouch leaves medkit", len(opened_item(base, "Medkit")), 1)
    photo("FullPouch")
    yield from face(*bed[:2])
    check("cold cabinet streamed out", len(opened_item(base, "Medkit")), 0)
    check("hurt before healing", kit.take_hit(45., None), True)
    yield from input_action(pc, "FarmHeal")
    yield from until(lambda: kit.get_medkits() == 8, "use medkit")
    yield from frames(65)
    yield from face(*cold)
    case, = opened_item(base, "Medkit")
    yield from aim(case.get_actor_bounds(False)[0].to_tuple())
    yield from interact()
    check("recover previously refused medkit", kit.get_medkits(), 9)
    check("cold cabinet emptied", len(opened_item(base, "Medkit")), 0)
    check("no accidental shot", kit.get_shot_serial(), serial)
    yield from stop()


exec(look[look.index("def tick(_dt):"):])
