"""Use the Vitals suite on Main. Only the temporary PIE character and inventory change."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/Vitals"


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    world, pc, _, mode = yield from start()
    mode.speed(1)
    kit = pc.get_expedition_loadout()

    def set_reserve(meter, value):
        # A regular editor notification reconstructs the pawn and its camera.
        kit.set_editor_property(meter, value, notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)

    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    ui = pc.get_editor_property("terminal")
    sub, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
            if isinstance(s.get_outer(), unreal.LocalPlayer)]
    clock = lambda: unreal.GameplayStatics.get_time_seconds(world)
    needs = lambda: (kit.get_hunger(), kit.get_thirst())
    for actor in actors(world, unreal.Actor):
        if actor.get_class().get_name() in ("CityInfectedDirector", "CitySiegeDirector", "NightWatch"):
            actor.set_actor_tick_enabled(False)

    def hold(seconds, *keys):
        actions = [unreal.find_object(pc, "Farm" + key) for key in keys]
        end = clock() + seconds
        deadline = time.monotonic() + 30
        while clock() < end:
            if time.monotonic() > deadline:
                raise TimeoutError(str(keys))
            for action in actions:
                sub.inject_input_vector_for_action(action, unreal.Vector(1, 0, 0), [], [])
            yield

    def photo(name):
        yield from frames(8)
        ui.command("Capture")
        (root / "Saved/Greyline.png").replace(output / (name + ".png"))
        report["screenshots"].append(name + ".png")
        unreal.log("VITALS_CAPTURE " + name)

    def loss(label, seconds, *keys):
        before, start_time = needs(), clock()
        yield from hold(seconds, *keys)
        rates = [(a-b)/(clock()-start_time) for a, b in zip(before, needs())]
        report.setdefault("loss_per_game_second", {})[label] = rates
        return rates

    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 150)
    check("starting reserves", all(99 < x <= 100 for x in needs()), True)
    check("rested", kit.get_stamina(), 100.)
    yield from photo("Farm")
    mode.speed(0)
    paused = needs()
    yield from frames(12)
    check("pause freezes both meters", needs(), paused)
    # Compare game time at two rates. A real-time drain would only remove
    # one quarter as much per simulated hour when the clock is at 4x.
    seconds_per_hour = mode.get_editor_property("day_seconds") / 24
    for rate in (1, 4):
        mode.speed(rate)
        idle = yield from loss("idle " + str(rate), 3.)
        for meter, value, expected in zip(("hunger", "thirst"), idle, (5., 7.5)):
            check(f"{meter} hourly decline at {rate}x",
                  math.isclose(value * seconds_per_hour, expected, rel_tol=.06), True)
    mode.speed(1)

    # Stow two servings through the warehouse so the exercise uses real kit slots.
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    check("starter irrigation supply", kit.get_carry_quantity("Water"), 6)
    original = {}
    ui.command("Stock")
    for category, item in (("Water", "Water"), ("Food", "Food_Bread")):
        original[item] = kit.get_carry_quantity(item)
        check("stock " + item, stock.add_resource(item, 1), 1)
        ui.command(category)
        yield from frames()
        ui.command("TestClick_Pack_" + item)
        check("packed " + item, kit.get_carry_quantity(item), original[item] + 1)
    ui.command("Close")
    yield from input_action(pc, "FarmExploreView")
    yield from hold(.6)
    yield from photo("Shoulder")
    yield from input_action(pc, "FarmFirstPersonView")
    # Same clear stretch through the farm as the traversal and jetpack checks.
    move.stop_movement_immediately()
    pawn.set_actor_location(unreal.Vector(-5300, 0, 240), False, True)
    boom.set_world_rotation(unreal.Rotator(pitch=-4, yaw=0, roll=0), False, True)
    yield from hold(.85)
    check("on foot", pc.is_first_person(), True)
    yield from photo("Field")
    food, water = needs()
    yield from input_action(pc, "FarmBrake")
    check("jump costs stamina", kit.get_stamina(), 92.)
    check("jump uses food and water", food - kit.get_hunger() > .1 and water - kit.get_thirst() > .18, True)
    yield from until(lambda: kit.get_stamina() == 100., "recover from jump", 8)
    walk = yield from loss("walk", .75, "PanForward")
    check("moving", pawn.get_velocity().length() > 100, True)
    run = yield from loss("sprint", .85, "PanForward", "Sprint")
    check("running", pc.is_sprinting(), True)
    check("sprint costs stamina", kit.get_stamina() < 99, True)
    for i, meter in enumerate(("food", "water")):
        check(meter + " loss rises with effort", idle[i] < walk[i] < run[i], True)
    set_reserve("stamina", 1.)
    yield from hold(.55, "PanForward", "Sprint")
    check("exhaustion interrupts sprint", kit.is_exhausted() and not pc.is_sprinting(), True)
    yield from photo("Exhausted")
    yield from until(lambda: not kit.is_exhausted(), "catch breath", 12)
    check("ready to run", kit.get_stamina() >= 25, True)

    def recovery():
        set_reserve("stamina", 10.)
        start_time = clock()
        yield from hold(.7)
        return (kit.get_stamina() - 10.)/(clock()-start_time)

    normal = yield from recovery()
    check("ordinary recovery", normal > 0, True)
    for meter, item, damage in (("hunger", "Food_Bread", 2.), ("thirst", "Water", 3.)):
        set_reserve(meter, 18.)
        set_reserve("stamina", 100.)
        yield from frames()
        check(meter + " lowers maximum", 0 < kit.get_max_stamina() < 100, True)
        check(meter + " limits stamina", kit.get_stamina() <= kit.get_max_stamina(), True)
        rate = yield from recovery()
        check(meter + " slows recovery", 0 < rate < normal, True)
        yield from photo(meter.title() + "Warning")
        hp = kit.get_health()
        set_reserve(meter, 8.)
        mode.speed(4)
        yield from hold(5.5)
        mode.speed(1)
        check(meter + " damages health", kit.get_health(), hp - damage)
        yield from photo(meter.title())
        yield from input_action(pc, "FarmKit")
        check("backpack for " + item, pc.is_kit_open(), True)
        yield from photo(meter.title() + "Kit")
        ui.command("TestClick_" + item)
        check("ate or drank " + item, kit.get_carry_quantity(item), original[item])
        yield from input_action(pc, "FarmKit")
        check("returned to field after " + item, pc.is_kit_open(), False)
        check("both above warning", min(needs()) > 25, True)
        check("restored stamina ceiling", kit.get_max_stamina(), 100.)
        mode.speed(4)
        yield from hold(5.5)
        mode.speed(1)
        check("health loss stops after " + item, kit.get_health(), hp - damage)

    # Eating one serving from a harvest leaves the remaining units in hand.
    check("assign knife to A", kit.assign_slot(0, unreal.FieldWeapon.KNIFE), True)
    yield from input_action(pc, "FarmGear1")
    check("knife drawn", not kit.is_holstered() and kit.get_weapon() == unreal.FieldWeapon.KNIFE, True)
    corn = kit.get_carry_quantity("Crop_Corn")
    check("hold ear of corn", kit.take_in_hand("Crop_Corn", 3), True)
    check("crop stows knife", kit.is_holstered(), True)
    check("cannot overwrite held produce", kit.take_in_hand("Water", 1), False)
    yield from photo("Corn")
    old_food = kit.get_hunger()
    yield from input_action(pc, "FarmGear1")
    check("eat one ear", kit.get_held_count(), 2)
    check("corn restores hunger", abs(kit.get_hunger() - old_food - 15) < .3, True)
    yield from input_action(pc, "FarmGear2")
    check("put away remainder", kit.get_carry_quantity("Crop_Corn"), corn + 2)
    check("hand now empty", kit.get_held_count(), 0)
    check("packing doesn't draw a gun", kit.is_holstered(), True)
    yield from input_action(pc, "FarmInventory")
    yield from photo("Crops")
    ui.command("TestClick_Crop_Corn")
    check("eat a packed crop", kit.get_carry_quantity("Crop_Corn"), corn + 1)
    yield from input_action(pc, "FarmInventory")

    before = needs()
    check("medkit remains usable", kit.use_medkit(), True)
    check("medkit heals", kit.get_health(), 100.)
    check("medkit does not feed or hydrate", needs(), before)
    car = pc.get_rover()
    pawn.set_actor_location(car.get_actor_location() + unreal.Vector(0, -200, 127), False, True)
    yield from frames()
    yield from until(pc.can_enter_rover, "reach truck", 12)
    yield from input_action(pc, "FarmRover")
    check("boarded", pc.is_driving(), True)
    yield from photo("Cab")
    driving = yield from loss("truck", 2.37, "PanForward")
    check("truck moving", pc.get_rover_speed_kmh() > 4, True)
    check("driving costs time only", all(math.isclose(a, b, rel_tol=.06) for a, b in zip(idle, driving)), True)
    yield from hold(1.15, "Brake")
    yield from input_action(pc, "FarmRover")
    check("parked", pc.is_driving(), False)
    yield from hold(.6)

    # Both critical meters together should overcome the last five HP even
    # while hovering. Only successful extraction can raise depleted reserves.
    check("wounded", kit.take_hit(95., None), True)
    yield from input_action(pc, "FarmJetpack")
    yield from hold(.8, "Brake")
    check("airborne", pc.is_jetpack_active() and pc.get_jetpack_altitude_meters() > 3, True)
    for meter in ("hunger", "thirst"):
        set_reserve(meter, 4.)
    yield from photo("Flight")
    yield from hold(5.5)
    check("combined deprivation downs player", kit.is_downed(), True)
    check("no early refill", max(needs()) < 5, True)
    yield from until(lambda: not kit.is_downed(), "return to base", 15)
    check("back on foot", not pc.is_jetpack_active() and not pc.is_driving(), True)
    check("restored health", kit.get_health(), 100.)
    check("no starvation loop", min(needs()) >= 49.9, True)
    yield from photo("Recovered")

    # An occupied VTOL hides the pawn and disables its collision. Losing the
    # pilot must reset the craft and release both the camera and the capsule.
    yield from hold(3.1)
    plane, = [v for v in actors(world, unreal.GreylineRover) if str(v.get_vehicle_type()).lower() == "vtol"]
    pad = plane.get_actor_location()
    for side in (-1, 1):
        pawn.set_actor_location(pad + plane.get_actor_right_vector() * side * 343 + unreal.Vector(0, 0, 104), False, True)
        yield from frames(14)
        if pc.can_enter_rover() and pc.get_rover() == plane:
            break
    check("hurt before flight", kit.take_hit(98., None), True)
    yield from input_action(pc, "FarmRover")
    check("pilot seated", pc.is_driving() and pc.get_rover() == plane, True)
    yield from hold(1.35, "Brake")
    check("takeoff", plane.get_height_meters() > 1, True)
    set_reserve("hunger", 3.)
    yield from hold(5.4)
    check("pilot down", kit.is_downed() and not pc.is_driving(), True)
    check("aircraft on pad", (plane.get_actor_location() - pad).length() < 1, True)
    yield from until(lambda: not kit.is_downed(), "recover pilot", 15)
    check("pilot collision restored", pawn.get_actor_enable_collision(), True)
    check("pilot back in control", pc.get_view_target() == pawn, True)
    yield from stop()


exec(look[look.index("def tick(_dt):"):])
