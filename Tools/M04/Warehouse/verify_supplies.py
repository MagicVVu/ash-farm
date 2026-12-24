"""Rendered Main regression. Use the Supplies suite in Tools/Integration/verify_main.py."""

from pathlib import Path
import sys
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
scripts = root / "Tools/M04/Warehouse"
look = (scripts / "verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/Supplies"

FOOD = ("Water", "Food_Crackers", "Food_Apple", "Food_Bread", "Food_Rice")


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    sys.path.insert(0, str(scripts))
    try:
        import ny_supplies
        rows = ny_supplies.schedule()
    finally:
        sys.path.pop(0)
    records = b"".join(ny_supplies.RECORD.pack(*r["xyz"], r["yaw"], ny_supplies.NAMES.index(r["kind"]),
                                              r["count"], r["support"]) for r in rows)
    check("ground schedule up to date", ny_supplies.OUTPUT.read_bytes() ==
          b"AFD1" + len(rows).to_bytes(4, "little") + records, True)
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

    def set_reserve(meter, value):
        # A regular editor notification reconstructs the pawn and its camera.
        kit.set_editor_property(meter, value, notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)

    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    half = pawn.capsule_component.get_scaled_capsule_half_height()
    vec = unreal.Vector
    yield from input_action(pc, "FarmFirstPersonView")
    check("on foot", pc.is_first_person(), True)
    yield from frames(36)

    def photo(name):
        ui.command("Capture")
        (root / "Saved/Greyline.png").replace(output / (name + ".png"))
        report["screenshots"].append(name + ".png")
        unreal.log("SUPPLY_CAPTURE " + name)

    def nearest(kind, room, count=None):
        return min((r for r in rows if r["kind"] == kind and room in r["name"] and
                    (count is None or r["count"] == count)),
                   key=lambda r: math.hypot(*r["xyz"][:2]))

    def displayed(position):
        items = unreal.GameplayStatics.get_all_actors_with_tag(world, "CitySupply")
        return any(math.dist(a.get_actor_location().to_tuple(), position) < 2 for a in items)

    def face(row):
        move.stop_movement_immediately()
        pawn.set_actor_location(vec(*row["feet"]) + vec(0, 0, half + 2), False, True)
        yield from frames(18)
        eye = pawn.get_actor_location() + vec(0, 0, 68)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, vec(*row["aim"])), False, True)
        yield from frames(21)

    def pick(row, name, verify):
        yield from face(row)
        photo(name)
        x, y, z = row["xyz"]
        item = (x, y, z + row.get("support", 0)*56)
        check(name + " loaded", displayed(item), True)
        check(name + " standing", move.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING, True)
        serial = kit.get_shot_serial()
        yield from input_action(pc, "FarmInteract")
        yield from frames(5)
        if kit.get_held_count():
            check(name + " holstered",kit.is_holstered(),True)
            check(name + " in hand",kit.get_held_count(),row.get("count",1))
            yield from input_action(pc,"FarmGear2")
        check(name + " collected", verify(), True)
        check(name + " removed", displayed(item), False)
        check(name + " no accidental shot", kit.get_shot_serial(), serial)
        yield from input_action(pc, "FarmInteract")
        check(name + " no duplicate", verify(), True)

    def weapon_state():
        return (kit.get_slot_weapon(0), kit.get_slot_weapon(1), kit.is_holstered())

    opening = {item: kit.get_carry_quantity(item) for item in FOOD}
    market = nearest("Rice", "Market", 1)
    for i, room in enumerate(("Purifier", "Dorm", "Market", "Kitchen", "Market")):
        name = FOOD[i].removeprefix("Food_")
        row = nearest(name, room, 1)
        yield from pick(row, name, lambda: kit.get_carry_quantity(FOOD[i]) == opening[FOOD[i]] + 1)
    # Test the corresponding meter at its upper bound without depending on
    # how long streaming the five pickup locations took.
    for meter, item in (("thirst", "Water"), ("hunger", "Food_Apple")):
        set_reserve(meter, 100.)
        check("full " + meter + " disables slot", kit.can_consume_provision(item), False)
        check("full " + meter + " rejects serving", kit.consume_provision(item), False)
        check("kept " + item, kit.get_carry_quantity(item), opening[item] + 1)
    set_reserve("thirst", 36.)
    set_reserve("hunger", 58.)
    check("drink at full HP", kit.get_health(), 100.)
    check("water slot enabled", kit.can_consume_provision("Water"), True)
    yield from input_action(pc, "FarmKit")
    yield from frames(6)
    photo("Provisions")
    food, water = kit.get_hunger(), kit.get_thirst()
    ui.command("TestClick_Water")
    yield from input_action(pc,"FarmKit")
    # The world continues to run during the click.
    check("drink from kit", abs(kit.get_thirst() - water - 35.) < .3, True)
    check("water does not feed", abs(kit.get_hunger() - food) < .3, True)
    check("consumes one", kit.get_carry_quantity("Water"), opening["Water"])
    for i, value in enumerate((15, 20, 30, 40), 1):
        set_reserve("hunger", 30.)
        water = kit.get_thirst()
        hp = kit.get_health()
        check("eat " + FOOD[i], kit.consume_provision(FOOD[i]), True)
        check("restore " + FOOD[i], kit.get_hunger(), 30. + value)
        check("no hydration " + FOOD[i], kit.get_thirst(), water)
        check("no healing " + FOOD[i], kit.get_health(), hp)
        check("one serving spent " + FOOD[i], kit.get_carry_quantity(FOOD[i]), opening[FOOD[i]])
        for n in range(opening[FOOD[i]]):
            set_reserve("hunger", 30.)
            check(f"use starter {FOOD[i]} {n+1}", kit.consume_provision(FOOD[i]), True)
        check("none left " + FOOD[i], kit.get_carry_quantity(FOOD[i]), 0)
        check("empty " + FOOD[i], kit.consume_provision(FOOD[i]), False)
        if i == 1:
            check("injure before other meals", kit.take_hit(65., None), True)
    original = weapon_state()
    carbine = nearest("Rifle", "police")
    before = kit.get_ammo()
    yield from pick(carbine, "Carbine",
                    lambda: kit.has_rifle() and weapon_state() == original and kit.get_ammo() == before + 30)
    check("Draw A carbine",kit.press_slot(0),True)
    ammo = nearest("Ammo556", "police")
    before = kit.get_ammo()
    yield from pick(ammo, "Ammunition", lambda: kit.get_ammo() == before + ammo["count"])
    check("rounds in magazine", kit.get_magazine() > 0, True)
    original = weapon_state()
    before = kit.get_carry_quantity("Materials")
    yield from pick(nearest("Laser", "wtc"), "Security",
                    lambda: kit.owns(unreal.FieldWeapon.LASER) and weapon_state() == original
                    and kit.get_carry_quantity("Materials") == before + 2)
    check("district unloaded", displayed(market["xyz"]), False)
    # Anchors on the Brooklyn kitchen's second floor and a third-floor police desk.
    upper = dict(feet=(-463.2, 5761, 360), xyz=(-463.2, 5649, 454), aim=(-463.2, 5649, 459))
    yield from pick(upper, "Kitchen2F", lambda: kit.get_carry_quantity("Food_Apple") == 1)
    police = dict(feet=(43588.9, 30184.5, 725.6), xyz=(43653.9, 30075.5, 803.6),
                  aim=(43653.9, 30075.5, 809.6))
    before = kit.get_ammo()
    yield from pick(police, "Police3F", lambda: kit.get_ammo() > before)
    yield from face(upper)
    check("upstairs stays collected", displayed(upper["xyz"]), False)
    yield from face(market)
    check("ground stays collected", displayed(market["xyz"]), False)
    yield from pick(nearest("Water", " fire "), "FireStation", lambda: kit.get_carry_quantity("Water") == opening["Water"]+1)

    # Both the lift and the shelf are in range. E follows the item prompt
    # only while aimed at the shelf, then reverts to the lift.
    shelf = dict(feet=(4795, 32238, 1037), xyz=(5016.1, 32199.1, 1133), aim=(5016.1, 32199.1, 1138))
    yield from face(shelf)
    photo("LiftShelf")
    check("shelf item", displayed(shelf["xyz"]), True)
    yield from input_action(pc, "FarmInteract")
    yield from input_action(pc,"FarmGear2")
    check("shelf takes priority", kit.get_carry_quantity("Food_Bread"), 1)
    check("lift still closed", str(ui.get_page()), "None")
    yield from input_action(pc, "FarmInteract")
    check("lift still available", str(ui.get_page()), "CityLift")
    ui.command("Close")
    yield from frames()

    # Put the last box over the 300-round limit. Both the box and its
    # remaining count must survive a round trip to a different district.
    boxes = sorted((r for r in rows if r["kind"] == "Ammo556" and r != ammo),
                   key=lambda r: (-r["count"], math.hypot(*r["xyz"][:2])))
    for box in boxes:
        before = kit.get_ammo()
        if before + box["count"] == 300:
            continue
        yield from face(box)
        yield from input_action(pc, "FarmInteract")
        check(box["name"] + " ammunition", kit.get_ammo(), min(300, before + box["count"]))
        if kit.get_ammo() == 300:
            break
    check("ammo cap", kit.get_ammo(), 300)
    check("partial box left", displayed(box["xyz"]), True)
    yield from input_action(pc, "FarmInteract")
    check("full reserve leaves box", displayed(box["xyz"]), True)
    yield from face(upper)
    check("partial box unloaded", displayed(box["xyz"]), False)
    yield from face(box)
    check("partial box returned", displayed(box["xyz"]), True)
    photo("Remainder")
    leftover = before + box["count"] - 300
    check("Draw rifle after pickup",kit.press_slot(0),True)
    if kit.get_magazine() < leftover + 1:
        check("top up magazine", kit.reload(), True)
        yield from until(lambda: not kit.is_reloading(), "reload")
    for _ in range(leftover + 1):
        yield from until(pc.fire_expedition_rifle, "fire carbine", 4)
    yield from face(box)
    yield from input_action(pc, "FarmInteract")
    check("only remaining rounds granted", kit.get_ammo(), 299)
    check("last rounds taken", displayed(box["xyz"]), False)

    store = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    prior = store.get_quantity("Food_Apple")
    check("deposit apple", pc.deposit_expedition_pack("Food_Apple"), True)
    check("stored once", store.get_quantity("Food_Apple"), prior + 1)
    check("pack cleared", kit.get_carry_quantity("Food_Apple"), 0)
    ui.command("Stock")
    ui.command("Food")
    yield from frames(12)
    photo("Pantry")
    ui.command("TestClick_Pack_Food_Apple")
    yield from frames()
    check("withdraw from ledger", kit.get_carry_quantity("Food_Apple"), 1)
    check("warehouse debited", store.get_quantity("Food_Apple"), prior)
    ui.command("Close")
    set_reserve("hunger", 93.)
    check("repacked food usable", kit.consume_provision("Food_Apple"), True)
    check("food capped", kit.get_hunger(), 100.)
    check("food leaves injuries for medkits", kit.get_health(), 35.)
    before = kit.get_medkits()
    aid = nearest("Medkit", " hospital ")
    yield from pick(aid, "FirstAid", lambda: kit.get_medkits() == before+1)
    # A stationary player sees a new item without reloading the street.
    game = unreal.GameplayStatics
    normal_speed = game.get_global_time_dilation(world)
    try:
        game.set_global_time_dilation(world, 10.)
        yield from until(lambda: displayed(aid["xyz"]), "nearby medkit restocked", 60)
    finally:
        game.set_global_time_dilation(world, normal_speed)
    yield from pick(aid, "RestockedAid", lambda: kit.get_medkits() == before+2)
    # The police counter was unloaded throughout the wait. Both of its
    # replacement pickups use the pistol reserve, preserving the active slots.
    original = weapon_state()
    before = kit.get_carry_quantity("Ammo_50AE")
    yield from pick(carbine, "RestockedPistol", lambda: weapon_state() == original
                    and kit.get_carry_quantity("Ammo_50AE") == before+7)
    yield from pick(ammo, "RestockedPistolBox", lambda: weapon_state() == original
                    and kit.get_carry_quantity("Ammo_50AE") == before+14)
    before = kit.get_carry_quantity("Water")
    bundle = nearest("Water", "Purifier", 3)
    yield from pick(bundle, "WaterReserve", lambda: kit.get_carry_quantity("Water") == before+3)
    yield from face(upper)
    yield from face(bundle)
    check("bundle stays collected", displayed(bundle["xyz"]), False)
    yield from stop()


exec(look[look.index("def tick(_dt):"):])
