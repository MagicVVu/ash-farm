"""Main PIE. Naturally spawned infected attack a truck, jetpack pilot and VTOL.

Start with PIE stopped. ASHFARM_ROVER_QUIT=1 closes the dedicated editor.
Results and samples are written to Saved/InfectedTransit/main-pie.json.
"""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():", 1)[0])
output = root / "Saved/InfectedTransit"
output.mkdir(parents=True, exist_ok=True)


def exercise():
    check("map", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "daylight", 180)
    state.set_editor_property("minute", 712)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    kit = pc.get_expedition_loadout()
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    truck, = [car for car in actors(world, unreal.GreylineRover)
              if str(car.get_vehicle_type()).casefold() == "truck"]
    vtol, = [car for car in actors(world, unreal.GreylineRover)
             if str(car.get_vehicle_type()).casefold() == "vtol"]
    clock = lambda: unreal.GameplayStatics.get_time_seconds(world)
    vec = unreal.Vector

    def wait(seconds):
        end = clock() + seconds
        yield from until(lambda: clock() >= end, "advance simulation")

    def street():
        return [a for a in actors(world, unreal.CityInfected) if not a.is_dead() and not a.is_raider()]

    # The director's shuffled bag supplies both subjects. Only position the
    # fixtures between trials. No changes to AI state, damage or flight mode.
    pawn.set_actor_location(vec(58000, -52800, 103), False, True)
    yield from until(lambda: {"Walker", "Spitter"} <= {str(a.get_variant()) for a in street()},
                     "natural Walker and Spitter", 75)
    subjects = {str(a.get_variant()): a for a in street()}
    walker, spitter = subjects["Walker"], subjects["Spitter"]
    report["subjects"] = {str(a.get_variant()): dict(name=a.get_name(), spawn=str(a.get_spawn_point()))
                          for a in (walker, spitter)}
    # The road under the elevated rail limits a standing player's climb to
    # 3.6 m. Find a junction with real overhead clearance for the aircraft.
    def clear(a, b, half):
        hit = unreal.SystemLibrary.box_trace_single_by_profile(
            world, a, b, half, unreal.Rotator(), "Pawn", False, [pawn], unreal.DrawDebugTrace.NONE, False)
        return not hit or not hit.to_dict()["blocking_hit"]

    def open_junction():
        for y in (-48000, -57600, -43200):
            for x in (66000, 62000, 70000, 58000, 74000):
                p = vec(x, y, 2)
                if (clear(p+vec(0, 0, 119), p+vec(0, 0, 1600), vec(280, 265, 90))
                        and clear(p+vec(-900, 0, 119), p+vec(960, 0, 119), vec(190, 243, 90))):
                    return p
        raise AssertionError("No clear intersection for a 16 m climb")

    arena = open_junction()
    report["street"] = str(arena)
    parked = arena + vec(-900, 0, 0)
    active = []
    history = report["samples"] = []
    stage = "truck"

    def isolate():
        # Keep bystanders (including late arrivals) asleep within the local
        # retirement radius. A newly arriving NPC cannot spoil hit attribution.
        for i, a in enumerate(street()):
            if a not in active and a.get_actor_location().y < arena.y + 4700:
                a.set_actor_location(arena + vec(-850 + 100*i, 5100, 0), False, True)

    def attack(subject, origin, victim):
        active.append(subject)
        subject.set_actor_location(origin, False, True)
        before, count = victim(), subject.get_attack_count()
        yield from until(lambda: str(subject.get_action()) == "Windup", stage + " windup", 15)
        yield from until(lambda: subject.get_attack_count() > count and victim() < before,
                         stage + " hit", 15)
        altitude = vtol.get_height_meters() if stage == "vtol" else pc.get_jetpack_altitude_meters()
        report.setdefault("hits", {})[stage] = dict(before=before, after=victim(), altitude=altitude)
        if stage != "vtol":
            active.remove(subject)
            isolate()

    def climb(action, reached):
        inputs, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                   if isinstance(s.get_outer(), unreal.LocalPlayer)]
        key = unreal.find_object(pc, action)
        deadline = time.monotonic() + 10
        while not reached():
            if not pc.is_jetpack_active() or time.monotonic() >= deadline:
                raise AssertionError(f"{stage} failed at {pc.get_jetpack_altitude_meters()} m")
            inputs.inject_input_vector_for_action(key, vec(1, 0, 0), [], [])
            yield
        yield from frames(3)

    def trial():
        nonlocal stage
        truck.set_actor_location_and_rotation(parked, unreal.Rotator(yaw=0), False, True)
        pawn.set_actor_location(parked + vec(0, -200, 115), False, True)
        yield from until(lambda: pc.can_enter_rover() and pc.get_rover() == truck, "truck door", 12)
        yield from input_action(pc, "FarmRover")
        check("occupied truck", pc.is_driving() and pc.get_rover() == truck, True)
        check("intact hull", truck.get_hull_percent(), 100.)
        driver_hp = kit.get_health()
        # The hull's half-width is 104 cm. Approach its passenger side,
        # beyond the hidden driver capsule's normal melee reach.
        yield from attack(walker, truck.get_actor_location() + vec(0, 220, 0), truck.get_hull_percent)
        check("truck damaged", 0 < truck.get_hull_percent() < 100, True)
        check("driver protected", kit.get_health(), driver_hp)
        check("still driving", pc.is_driving(), True)
        yield from shot(pc.get_editor_property("terminal"), "TruckHull")
        yield from input_action(pc, "FarmRover")
        check("can leave damaged truck", pc.is_driving(), False)

        stage = "hover"
        pawn.set_actor_location(arena + vec(0, 0, 108), False, True)
        yield from frames(4)
        yield from until(lambda: move.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING,
                         "boots on pavement", 8)
        yield from input_action(pc, "FarmJetpack")
        check("real jetpack", pc.is_jetpack_active(), True)
        yield from wait(.7)
        altitude = pc.get_jetpack_altitude_meters
        yield from climb("FarmDescend", lambda: altitude() < .78)
        check("hovering just above street", pc.is_jetpack_active() and .02 < altitude() < 1., True)
        yield from attack(walker, arena + vec(145, 0, 0), kit.get_health)
        check("bitten during powered flight", pc.is_jetpack_active(), True)

        stage = "acid"
        yield from climb("FarmBrake", lambda: pawn.get_actor_location().z >= 305)
        yield from wait(1.)  # clear the survivor's post-hit invulnerability
        check("above melee reach", 2 <= altitude() < 5, True)
        yield from attack(spitter, arena + vec(640, 0, 0), kit.get_health)
        check("acid hit during powered flight", pc.is_jetpack_active(), True)

        stage = "high"
        yield from climb("FarmBrake", lambda: pawn.get_actor_location().z > 920)
        yield from wait(1.)
        check("high flight", pc.is_jetpack_active() and altitude() > 8., True)
        before = kit.get_health()
        active.extend((walker, spitter))
        walker.set_actor_location(arena + vec(145, 0, 0), False, True)
        spitter.set_actor_location(arena + vec(640, 0, 0), False, True)
        counts = [a.get_attack_count() for a in (walker, spitter)]
        yield from wait(4.)
        check("out of reach", kit.get_health(), before)
        check("grounded enemies cannot attack high flight",
              [a.get_attack_count() for a in (walker, spitter)], counts)
        check("still airborne", pc.is_jetpack_active() and altitude() > 8., True)

        # Return under power before boarding the aircraft. As in Rover's
        # verify_fire, use the normal swept flight path with fixed input steps.
        active.clear()
        isolate()
        stage = "landing"
        yield from climb("FarmDescend", lambda: not pc.is_jetpack_active())
        pawn.set_actor_location(arena + vec(0, -364, 115), False, True)
        vtol.set_actor_location_and_rotation(arena, unreal.Rotator(yaw=0), False, True)
        yield from until(lambda: pc.can_enter_rover() and pc.get_rover() == vtol, "VTOL door", 12)
        yield from input_action(pc, "FarmRover")
        check("occupied VTOL", pc.is_driving() and pc.get_rover() == vtol, True)

        def lift(steps):
            for i in range(steps + 30):
                vtol.set_flight_and_fire(1. if i < steps else 0., False)
                vtol.drive(1./60., 0., 0., True)

        stage = "vtol"
        lift(14)
        check("low VTOL hover", 1.5 < vtol.get_height_meters() < 3., True)
        pilot_hp = kit.get_health()
        yield from attack(spitter, arena + vec(940, 0, 0), vtol.get_hull_percent)
        check("pilot protected", kit.get_health(), pilot_hp)
        yield from shot(pc.get_editor_property("terminal"), "LowFlight")

        stage = "escape"
        # Follow the same attacker without moving it. Stay below the 12 m
        # streaming cut-off, so escaping must come from attack range alone.
        lift(26)
        check("VTOL escape altitude", vtol.get_height_meters() > 8., True)
        hull = vtol.get_hull_percent()
        count = spitter.get_attack_count()
        yield from wait(4.)
        check("VTOL out of reach", vtol.get_hull_percent(), hull)
        check("no further acid attacks", spitter.get_attack_count(), count)
        check("safe pilot", pc.is_driving() and kit.get_health() == pilot_hp, True)

    for _ in trial():
        isolate()
        if not history or clock() - history[-1]["t"] >= .08:
            history.append(dict(stage=stage, t=round(clock(), 3), hp=kit.get_health(),
                                hull=truck.get_hull_percent(), height=pc.get_jetpack_altitude_meters(),
                                vtol_hull=vtol.get_hull_percent(), vtol_height=vtol.get_height_meters(),
                                targets=[dict(kind=str(a.get_variant()), action=str(a.get_action()),
                                              position=str(a.get_actor_location()), attacks=a.get_attack_count())
                                         for a in active]))
        yield
    yield from stop()


exec("def tick(dt):" + harness.split("def tick(dt):", 1)[1])
