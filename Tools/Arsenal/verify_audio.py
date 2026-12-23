"""Play Main with a live mixer. Use actual ammunition, input actions and the first night raid."""
from pathlib import Path
import unreal


root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/Arsenal/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():", 1)[0])
output = root / "Saved/ArsenalAudio"


def exercise():
    output.mkdir(exist_ok=True, parents=True)
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    bank, = [s for s in unreal.ObjectIterator(unreal.AshFarmFoley) if s.get_outer() == world]
    yield from until(bank.is_ready, "weapon audio ready", 45)
    count = bank.get_play_count
    kit = pc.get_expedition_loadout()
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    inputs, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
               if isinstance(s.get_outer(), unreal.LocalPlayer)]
    select = unreal.find_object(pc, "FarmSelect")
    vec = unreal.Vector

    def key(action):
        yield from input_action(pc, "Farm" + action)

    def wait(seconds):
        end = unreal.GameplayStatics.get_time_seconds(world) + seconds
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= end, "weapon timer")

    def face(pitch):
        boom.set_world_rotation(unreal.Rotator(pitch=pitch, yaw=0, roll=0), False, True)
        yield from frames(5)

    def assign(slot, weapon):
        ui.command("TestClick_Pack" + slot)
        yield from frames(4)
        ui.command("TestClick_" + weapon)
        yield from frames(4)
        expected = getattr(unreal.FieldWeapon, "DESERT_EAGLE" if weapon == "DesertEagle" else weapon.upper())
        check("assign " + weapon, kit.get_slot_weapon(0 if slot == "A" else 1) == expected, True)

    def hold_until(done, seconds):
        deadline = time.monotonic() + seconds
        while not done():
            if time.monotonic() >= deadline:
                raise TimeoutError(f"Held fire with {kit.get_weapon_name()} and {kit.get_magazine()} loaded")
            inputs.inject_input_vector_for_action(select, vec(1, 0, 0), [], [])
            yield
        for _ in range(8):
            inputs.inject_input_vector_for_action(select, vec(1, 0, 0), [], [])
            yield
        yield from frames()

    yield from key("FirstPersonView")
    yield from wait(.55)
    draws = lambda: [count(k + "Draw") for k in ("Carbine", "Rocket", "Laser", "Knife", "DesertEagle")]
    check("empty hands on entry", kit.is_holstered(), True)
    check("no ghost draw", draws(), [0, 0, 0, 0, 0])
    check("starter ammo", [kit.get_ammo(), kit.get_carry_quantity("Ammo_Rocket"),
                           kit.get_carry_quantity("Ammo_50AE")], [90, 5, 28])
    yield from key("Gear1")
    yield from wait(.45)
    check("draw from starter slot A", draws(), [1, 0, 0, 0, 0])
    yield from key("Gear1")
    yield from wait(.25)
    check("same key holsters", [kit.is_holstered(), count("CarbineStow")], [True, 1])
    yield from key("Gear1")
    yield from wait(.45)
    yield from face(32)
    check("redraw", count("CarbineDraw"), 2)
    yield from key("Select")
    check("carbine report", count("CarbineFire"), 1)
    yield from key("Reload")
    check("manual reload", count("CarbineReload"), 1)
    yield from until(lambda: not kit.is_reloading(), "manual reload")
    check("magazine seated", kit.get_magazine(), 30)
    yield from hold_until(lambda: count("CarbineEmpty") > 0, 35)
    check("reserve used", kit.get_ammo(), 0)
    check("two automatic reloads after manual reload", count("CarbineReload"), 3)
    check("held empty trigger clicks once", count("CarbineEmpty"), 1)
    check("one report per cartridge", count("CarbineFire"), 90)
    yield from wait(.5)
    yield from key("Select")
    check("fresh squeeze clicks again", count("CarbineEmpty"), 2)

    yield from key("Gear2")
    yield from wait(.45)
    check("stow rifle and draw starter B", [count("CarbineStow"), count("RocketDraw")], [2, 1])
    # The 4.6 m blast can hurt the shooter. Airbursts are still in the sound's attenuation range.
    yield from face(55)
    health = kit.get_health()
    for i in range(5):
        yield from key("Select")
        yield from until(lambda: not kit.has_rocket_in_flight(), "rocket impact")
        check("rocket launch", count("RocketFire"), i + 1)
        check("rocket detonation", count("RocketBlast"), i + 1)
        check("blast clear of shooter", kit.get_health(), health)
        yield from wait(.6)
        if i < 4:
            yield from key("Reload")
            yield from until(lambda: not kit.is_reloading(), "launcher ready")
            check("rocket reload", count("RocketReload"), i + 1)
    yield from key("Select")
    check("out of rockets", count("RocketEmpty"), 1)

    yield from key("Kit")
    yield from wait(.25)
    check("pack stows launcher", count("RocketStow"), 1)
    yield from assign("B", "DesertEagle")
    yield from assign("A", "DesertEagle")
    check("pistol swap moves carbine to B", kit.get_slot_weapon(1) == unreal.FieldWeapon.RIFLE, True)
    check("pistol swap is silent", draws(), [2, 1, 0, 0, 0])
    yield from key("Gear1")
    yield from wait(.4)
    check("draw pistol from A", [kit.get_weapon_name(), count("DesertEagleDraw")], ["Desert Eagle", 1])
    check("pistol starts loaded", [kit.get_magazine(), kit.get_reserve()], [7, 21])
    deadline = unreal.GameplayStatics.get_time_seconds(world) + .5
    yield from hold_until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= deadline, 5)
    check("one pistol report per squeeze", [count("DesertEagleFire"), kit.get_magazine()], [1, 6])
    yield from key("Reload")
    check("manual pistol reload", count("DesertEagleReload"), 1)
    yield from until(lambda: not kit.is_reloading(), "pistol magazine seated")
    check("pistol reload conserves .50 AE", [kit.get_magazine(), kit.get_reserve()], [7, 20])
    for i in range(27):
        if not kit.get_magazine():
            yield from key("Select")
            check("empty magazine starts reload", kit.is_reloading(), True)
            yield from until(lambda: not kit.is_reloading(), "pistol ready")
        yield from key("Select")
        check("pistol report", count("DesertEagleFire"), i + 2)
        yield from wait(.34)
    check("pistol reserves spent", kit.get_carry_quantity("Ammo_50AE"), 0)
    check("manual and three automatic pistol reloads", count("DesertEagleReload"), 4)
    yield from key("Select")
    check("empty pistol clicks once", count("DesertEagleEmpty"), 1)
    yield from key("Kit")
    yield from wait(.25)
    check("pack stows pistol", count("DesertEagleStow"), 1)
    yield from assign("A", "Laser")
    yield from assign("B", "Knife")
    check("slot assignment alone is silent", draws(), [2, 1, 0, 0, 1])
    yield from key("Gear1")
    yield from wait(.45)
    check("stow pistol and draw laser", [count("DesertEagleStow"), count("LaserDraw")], [1, 1])
    yield from face(32)
    yield from hold_until(kit.is_overheated, 10)
    check("beam pulses", 1 < count("LaserFire") <= 12, True)
    check("thermal lock vents once", count("LaserEmpty"), 1)
    yield from until(lambda: not kit.is_overheated(), "cooled laser")
    check("thermal reset", count("LaserReload"), 1)
    yield from key("Select")
    yield from key("Reload")
    check("manual laser vent", count("LaserReload"), 2)
    yield from until(lambda: not kit.is_reloading(), "vented laser")
    check("manual vent fully cools laser", kit.get_heat(), 0.)
    yield from key("Gear2")
    yield from wait(.4)
    check("new B swaps to knife", [count("LaserStow"), count("KnifeDraw")], [1, 1])
    yield from face(28)
    yield from key("Select")
    check("swing in air", count("KnifeFire"), 1)
    check("no false impact", count("KnifeHit"), 0)
    yield from wait(.5)
    yield from face(-76)
    yield from key("Select")
    check("strike pavement", count("KnifeHit"), 1)
    yield from wait(.5)

    check("take water in hand", kit.take_in_hand("Water", 2), True)
    yield from wait(.35)
    check("water displaces knife", [count("KnifeStow"), count("PickWater")], [1, 1])
    yield from key("Gear1")
    yield from wait(.55)
    check("A drinks from hand", [count("DrinkWater"), kit.get_held_count()], [1, 1])
    yield from key("Gear2")
    yield from wait(.55)
    check("B packs the other bottle", [count("PickWater"), kit.get_held_count()], [2, 0])
    check("consumable keys never draw weapons", draws(), [2, 1, 1, 1, 1])

    watch, = actors(world, unreal.NightWatch)
    gate = watch.get_gate()
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    movement.stop_movement_immediately()
    pawn.set_actor_location(gate + vec(-900, 1080, 356), False, True)
    yield from wait(.25)
    check("roadway rejected", watch.deploy(gate + vec(-400, 0, 0), False), False)
    check("rejected mount silent", count("TurretMount"), 0)
    for side in (-1, 1):
        pads = (gate + vec(-x, side * y, 0) for x in (350, 505, 690, 815, 940) for y in (385, 545, 690))
        check("deploy defence", any(watch.deploy(p, side > 0) for p in pads), True)
        yield from wait(.45)
    check("two audible deployments", count("TurretMount"), 2)
    guns = actors(world, unreal.WatchGun)
    state.set_editor_property("minute", 1200)
    yield from until(lambda: count("TurretFire") and count("TurretBeam"), "both turrets audible", 40)
    check("both turrets engaged", all(g.get_shots() > 0 for g in guns), True)
    check("machine gun reports", count("TurretFire") > 0, True)
    check("laser turret reports", count("TurretBeam") > 0, True)
    check("recover sentry", watch.pack(guns[0]), True)
    check("one pack sound", count("TurretPack"), 1)
    yield from stop()


exec("def tick(dt):" + harness.split("def tick(dt):", 1)[1].replace("ARSENAL_PIE", "ARSENAL_AUDIO_PIE"))
