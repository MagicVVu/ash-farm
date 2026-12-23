"""Exercise movement and damage sounds in Main PIE with a live audio mixer."""
from pathlib import Path

import unreal


root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/PlayerAudio"


def exercise():
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    game = unreal.GameplayStatics
    state = game.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    bank, = [s for s in unreal.ObjectIterator(unreal.AshFarmFoley) if s.get_outer() == world]
    yield from until(bank.is_ready, "load player sounds", 45)
    # Keep unrelated combat from adding injury cues during the recovery checks.
    for actor in actors(world, unreal.Actor):
        if actor.get_class().get_name() in ("CityInfectedDirector", "CitySiegeDirector", "NightWatch"):
            actor.set_actor_tick_enabled(False)
    pawn = game.get_player_pawn(world, 0)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    half = pawn.capsule_component.get_scaled_capsule_half_height
    kit = pc.get_expedition_loadout()
    inputs, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
               if isinstance(s.get_outer(), unreal.LocalPlayer)]
    count = bank.get_play_count
    loc = pawn.get_actor_location
    steps = {gait: [gait + surface + variant for surface in ("Hard", "Dirt", "Wood", "Metal")
                    for variant in "ABC"] for gait in ("Walk", "Run", "Sneak")}

    def footfalls():
        return sum(count(cue) for cues in steps.values() for cue in cues)

    def injuries():
        return [count("HurtA") + count("HurtB"), count("HurtHeavy"), count("Downed"), count("Recover")]

    def grounded():
        return move.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING

    def hold(seconds, *keys):
        actions = [unreal.find_object(pc, "Farm" + key) for key in keys]
        end = game.get_time_seconds(world) + seconds
        deadline = time.monotonic() + 30
        while game.get_time_seconds(world) < end:
            if time.monotonic() > deadline:
                raise TimeoutError("Input " + str(keys))
            for action in actions:
                inputs.inject_input_vector_for_action(action, unreal.Vector(1, 0, 0), [], [])
            yield

    def stand(x=-5300, y=0):
        move.stop_movement_immediately()
        pawn.set_actor_location(unreal.Vector(x, y, tall + 6), False, True)
        boom.set_world_rotation(unreal.Rotator(pitch=-10, yaw=0, roll=0), False, True)
        yield from hold(.65)
        check("grounded near " + str(x), grounded(), True)

    yield from input_action(pc, "FarmFirstPersonView")
    yield from frames(64)
    check("first person", pc.is_first_person(), True)
    tall = half()
    report["gaits"] = {}
    for gait, seconds, keys in (("Walk", 1.65, ()), ("Run", 1.05, ("Sprint",)),
                                ("Sneak", 2.4, ("Descend",))):
        yield from stand()
        origin = loc()
        idle = footfalls()
        down, up = count("CrouchDown"), count("StandUp")
        yield from hold(.65, *keys)
        check(gait + " stationary", footfalls(), idle)
        before = {cue: count(cue) for cue in steps[gait]}
        yield from hold(seconds, "PanForward", *keys)
        distance = (loc() - origin).length()
        heard = {cue: count(cue) - n for cue, n in before.items() if count(cue) > n}
        report["gaits"][gait] = dict(distance_cm=round(distance), sounds=heard)
        check(gait + " traversed the lane", grounded() and distance > 180, True)
        check(gait + " sprint state", pc.is_sprinting(), gait == "Run")
        check(gait + " crouch state", half() < tall - 10, gait == "Sneak")
        check(gait + " distinct contacts", len(heard) >= 2 and 2 <= sum(heard.values()) <= 12, True)
        change = int(gait == "Sneak")
        check(gait + " stance while held", [count("CrouchDown"), count("StandUp")], [down + change, up])
        yield from hold(.65)
        check(gait + " stance after release", [count("CrouchDown"), count("StandUp")],
              [down + change, up + change])
        stopped = footfalls()
        yield from hold(.85)
        check(gait + " quiet after stopping", footfalls(), stopped)

    yield from stand(-6500, 0)
    breath = count("WindedA") + count("WindedB")
    yield from hold(5.1, "PanForward", "Sprint")
    check("one breath after sustained sprint", count("WindedA") + count("WindedB"), breath + 1)
    yield from hold(.85)
    mask = [count("MaskOn"), count("MaskOff")]
    for _ in range(2):
        yield from input_action(pc, "FarmMaskToggle")
        yield from hold(.4)
    check("mask fastened and released", [count("MaskOn"), count("MaskOff")], [n+1 for n in mask])

    yield from stand()
    check("flat path", pc.can_vault(), False)
    jump, light, heavy = count("JumpOff"), count("LandLight"), count("LandHeavy")
    yield from hold(.03, "Brake")
    yield from until(lambda: not grounded(), "jump takeoff", 4)
    airborne = footfalls()
    yield from hold(.22, "PanForward")
    check("moving in air", not grounded() and pawn.get_velocity().x > 0, True)
    yield from hold(.03, "Brake")
    yield from until(grounded, "jump landing", 6)
    check("one takeoff despite second press", count("JumpOff"), jump + 1)
    check("no midair steps", footfalls(), airborne)
    check("single light landing", [count("LandLight"), count("LandHeavy")], [light + 1, heavy])
    check("jump safe", kit.get_health(), 100.)

    yield from stand(-7200, 1280)
    check("low wall", pc.can_vault(), True)
    grip, push, land = count("VaultGrip"), count("VaultPush"), count("VaultLand")
    yield from hold(.11, "PanForward")
    yield from hold(.075, "PanForward", "Brake")
    check("vault started", pc.is_vaulting(), True)
    yield from until(lambda: grounded() and not pc.is_vaulting(), "cleared wall", 6)
    check("opposite side", loc().x > -7010, True)
    check("grip and push once", [count("VaultGrip"), count("VaultPush")], [grip + 1, push + 1])
    check("one vault touchdown", count("VaultLand"), land + 1)
    check("no duplicate landing", [count("LandLight"), count("LandHeavy")], [light + 1, heavy])
    check("vault did not duplicate jump", count("JumpOff"), jump + 1)

    # Stage a hover over the same clear lane. Cutting the pack leaves the
    # character movement component in charge of impact velocity and damage.
    yield from stand()
    ground = loc()
    silent = footfalls()
    ignition = count("JetStart")
    shutdown = count("JetStop")
    yield from input_action(pc, "FarmJetpack")
    yield from hold(.75)
    check("jetpack active", pc.is_jetpack_active(), True)
    yield from hold(.38, "PanForward")
    check("flying across lane", loc().x - ground.x > 50, True)
    yield from hold(.75)
    pawn.set_actor_location(ground + unreal.Vector(0, 0, 800), False, True)
    yield from frames(5)
    check("release at eight metres", abs(loc().z - ground.z - 800) < 8, True)
    check("one ignition through sustained flight", count("JetStart"), ignition + 1)
    light, heavy = count("LandLight"), count("LandHeavy")
    yield from input_action(pc, "FarmJetpack")
    check("unpowered fall", pc.is_jetpack_active(), False)
    check("pack shut down once", count("JetStop"), shutdown + 1)
    yield from until(grounded, "heavy landing", 7)
    check("no walking sounds in flight or free fall", footfalls(), silent)
    check("single heavy landing", [count("LandLight"), count("LandHeavy")], [light, heavy + 1])
    check("impact damage from speed", abs(kit.get_health() - (100 - 500 / 12)) < 3, True)

    yield from hold(1.1)
    baseline = injuries()
    check("zero damage rejected", kit.take_hit(0., None), False)
    check("zero damage silent", injuries(), baseline)
    for i, damage in enumerate((5., 5., 35.)):
        before = injuries()
        impact = "HitCoat" if damage < 25 else "HitArmor"
        hits = count(impact)
        check("accepted hit " + str(i), kit.take_hit(damage, None), True)
        expected = before.copy()
        expected[1 if damage >= 25 else 0] += 1
        check("one pain cue " + str(i), injuries(), expected)
        check("invulnerability " + str(i), kit.take_hit(12., None), False)
        check("blocked hit silent " + str(i), injuries(), expected)
        check("one body impact " + str(i), count(impact), hits + 1)
        yield from hold(1.1)
    before = injuries()
    check("fatal hit", kit.take_hit(200., None), True)
    check("incapacitated", kit.is_downed(), True)
    check("cannot hit downed player", kit.take_hit(8., None), False)
    before[2] += 1
    check("only the downed sound", injuries(), before)
    quiet = footfalls()
    yield from hold(.75, "PanForward", "Sprint")
    check("downed input produces no steps", footfalls(), quiet)
    yield from until(lambda: not kit.is_downed(), "recovery at base", 15)
    check("restored health", kit.get_health(), 100.)
    before[3] += 1
    check("single recovery", injuries(), before)
    check("spawn protection", kit.take_hit(15., None), False)
    yield from hold(.5)
    check("spawn protection silent", injuries(), before)

    # Exercise the actual blast path too. One nearby explosion should
    # produce one impact and one pain response after protection expires.
    if not pc.is_first_person():
        yield from input_action(pc, "FarmFirstPersonView")
        yield from hold(.45)
    yield from stand()
    yield from hold(3.)
    yield from input_action(pc, "FarmGear2")
    yield from hold(.55)
    boom.set_world_rotation(unreal.Rotator(pitch=-57, yaw=0, roll=0), False, True)
    yield from frames(6)
    blast_cues = ("RocketBlast", "HitArmor", "HurtHeavy")
    expected = [count(cue) + 1 for cue in blast_cues]
    yield from input_action(pc, "FarmSelect")
    yield from until(lambda: not kit.has_rocket_in_flight(), "close rocket impact", 10)
    check("close blast causes heavy injury", 0. < kit.get_health() < 75., True)
    check("one blast, impact and pain", [count(cue) for cue in blast_cues], expected)
    yield from stop()


exec(look[look.index("def tick(_dt):"):].replace("ASHFARM_LOOK", "PLAYER_AUDIO"))
