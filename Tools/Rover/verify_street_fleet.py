"""Main PIE acceptance for the five street models at their actual kerbs.

Run the StreetFleet suite in Tools/Integration/verify_main.py. Only the observer
is repositioned. Every change of vehicle pose comes from the driving controls.
"""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():", 1)[0])
output = root / "Saved/StreetFleet"

MODELS = ("Taxi", "Police", "Sedan", "Bus", "Van")
PARTS = ("Body", "WheelFL", "WheelFR", "WheelRL", "WheelRR")
V = unreal.Vector
report.update(parking={}, routes={}, failures={})


def position(actor):
    return [round(v, 1) for v in actor.get_actor_location().to_tuple()]


def begin():
    world, pc, _, mode = yield from start()
    mode.speed(1)
    for actor in actors(world, unreal.Actor):
        if actor.get_class().get_name() in ("CityInfectedDirector", "CitySiegeDirector", "NightWatch"):
            actor.set_actor_tick_enabled(False)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 150)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    return world, pc


def vehicles(world, model):
    cars = [car for car in actors(world, unreal.GreylineRover)
            if str(car.get_vehicle_type()).casefold() == model.casefold()]
    return sorted(cars, key=lambda car: math.hypot(*car.get_actor_location().to_tuple()[:2]))


def mesh_parts(car):
    return {c.get_name(): c for c in car.get_components_by_class(unreal.StaticMeshComponent)
            if c.get_editor_property("static_mesh")}


def inspect_parking(world):
    points = []
    incomplete = []
    for model in MODELS:
        cars = vehicles(world, model)
        report["parking"][model] = [position(car) for car in cars]
        points.extend(report["parking"][model])
        for car in cars:
            missing = sorted(set(PARTS) - mesh_parts(car).keys())
            if missing:
                incomplete.append(dict(model=model, at=position(car), missing=missing))
    # Even two full-length buses end to end need less than ten metres.
    gap = min((math.dist(a[:2], b[:2]) for i, a in enumerate(points) for b in points[:i]), default=0)
    nearby = sum(math.hypot(*p[:2]) <= 20000 for p in points)
    report["fleet_size"] = len(points)
    report["within_200m"] = nearby
    report["minimum_spacing_cm"] = round(gap, 1)
    # The former 120 m parking grid produced 165 cars, seven near the farm.
    check("at least double the city fleet", len(points) >= 330, True)
    check("at least double the cars around the farm", nearby >= 14, True)
    check("all parked models have body and four wheels", incomplete, [])
    check("street parking has clearance", gap > 1000, True)


def route(world, pc, model, car, data):
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    arm = pawn.get_component_by_class(unreal.SpringArmComponent)
    state = unreal.GameplayStatics.get_game_state(world)
    sub, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
            if isinstance(s.get_outer(), unreal.LocalPlayer)]
    clock = lambda: unreal.GameplayStatics.get_time_seconds(world)

    def verify(label, predicate):
        check(model + " " + label, predicate, True)

    def hold(seconds, *names):
        actions = [unreal.find_object(pc, "Farm" + name) for name in names]
        end = clock() + seconds
        deadline = time.monotonic() + 20
        while clock() < end:
            if time.monotonic() > deadline:
                raise TimeoutError(str(names))
            for action in actions:
                sub.inject_input_vector_for_action(action, V(1, 0, 0), [], [])
            yield

    def photo(label):
        yield from shot(ui, model + label)
        unreal.log("STREET_CAPTURE " + model + label)

    def approach(point):
        pawn.set_actor_location(point, False, True)
        move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield from frames(3)  # Discard the old floor state after teleporting.
        deadline = clock() + .65
        yield from until(lambda: pc.can_enter_rover() or clock() > deadline, "settle at door")

    origin = car.get_actor_location()
    fwd = car.get_actor_forward_vector()
    right = car.get_actor_right_vector()
    bus = model == "Bus"
    van = model == "Van"
    door = 380 if bus else 86 if van else 20
    span = 206 if bus else 175
    height = 137 if bus else 97 if van else 75
    length = 455 if bus else 240 if van else 232 if model == "Police" else 225

    # Frame from the traffic side where possible. Check the actual lines of
    # sight so a pole or a concrete wall cannot fill the middle of the photo.
    def camera(front):
        def score(eye):
            clear = 0
            for fraction in (0., -.8, .8):
                aim = origin + fwd * (length * fraction) + V(0, 0, height)
                hit = unreal.SystemLibrary.line_trace_single(world, eye, aim, unreal.TraceTypeQuery.ECC_VISIBILITY,
                                                            True, [car, pawn], unreal.DrawDebugTrace.NONE, False)
                if not hit or not hit.to_dict()["blocking_hit"]:
                    clear += 1
            return clear

        scale = 1.92 if bus else 1.12 if van else 1.
        angles = [(291, -322, 81), (350, -256, 107), (295, 325, 88)]
        if bus and front > 0:
            # Look down the open lane so the route sign is legible and
            # nearby buildings stay clear of the back of the long body.
            angles = [(379, -255, 83)] + angles
        options = [origin + (fwd * (front * x) + right * y) * scale + V(0, 0, height + z * scale)
                   for x, y, z in angles]
        return max(options, key=score)

    def frame(eye, label):
        data[label + "_eye_cm"] = eye.to_tuple()
        pawn.set_actor_location(eye - V(0, 0, 68), False, True)
        arm.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, origin + V(0, 0, height)), False, True)
        ready = clock() + .18  # Allow at least one update of the season's lighting.
        yield from until(lambda: clock() >= ready, "settle lighting")
        yield from photo(label)

    # Same camera and original lighting rig at noon and dusk.
    move.stop_movement_immediately()
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
    unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
    try:
        state.set_editor_property("minute", 720)
        front = camera(1)
        yield from frame(front, "Day")
        yield from frame(camera(-1), "RearDay")
        state.set_editor_property("minute", 1080)
        yield from frame(front, "Dusk")
    finally:
        unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
        ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    parts = mesh_parts(car)
    verify("body and wheels", all(n in parts for n in PARTS))
    lamps = [c for c in car.get_components_by_class(unreal.SpotLightComponent) if c.get_name() in ("LampL", "LampR")]
    verify("headlights off when parked", len(lamps) == 2 and not any(c.is_visible() for c in lamps))
    state.set_editor_property("minute", 724)
    if bus:
        # Both folding doors are on the pavement side. First board through
        # the rear door, then exit in the same bay before using the front.
        yield from approach(origin - fwd * 120 + right * span + V(0, 0, 144))
        verify("rear door reachable", pc.can_enter_rover() and pc.get_rover() == car)
        data["rear_door_cm"] = position(pawn)
        yield from input_action(pc, "FarmRover")
        verify("F boards at rear door", pc.is_driving() and pc.get_rover() == car)
        yield from input_action(pc, "FarmRover")
        verify("F exits parked bus", not pc.is_driving())
        data["rear_exit_cm"] = position(pawn)
        offset = pawn.get_actor_location() - origin
        verify("exits on pavement side", offset.x*right.x + offset.y*right.y > 122)
    for side in ((1,) if bus else (-1, 1)):
        eye = origin + fwd * door + right * (side * span) + V(0, 0, 144 if bus else 114)
        arm.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, origin + fwd * door), False, True)
        yield from approach(eye)
        if pc.can_enter_rover() and pc.get_rover() == car:
            break
    verify("front door reachable", pc.can_enter_rover() and pc.get_rover() == car)
    data["door_cm"] = position(pawn)
    yield from photo("Door")
    yield from input_action(pc, "FarmRover")
    verify("F boards chosen car", pc.is_driving() and pc.get_rover() == car and pc.get_view_target() == car)
    verify("driver collision disabled", not pawn.get_actor_enable_collision())
    verify("headlights on", all(c.is_visible() for c in lamps))
    verify("cab camera", pc.is_first_person())
    yield from photo("Cab")
    yield from input_action(pc, "FarmFirstPersonView")
    verify("G chase view", not pc.is_first_person())
    yield from photo("Chase")

    # Pull away from the kerb. A right turn in reverse must decrease yaw
    # just like the left turn while moving forward.
    yaw = car.get_actor_rotation().yaw
    wheel = parts["WheelFL"]
    start_spin = wheel.get_world_rotation().pitch
    yield from hold(.48, "PanForward")
    spin = wheel.get_world_rotation().pitch - start_spin
    yield from hold(.20, "PanForward", "PanLeft")
    delta = car.get_actor_location() - origin
    data.update(speed_kmh=pc.get_rover_speed_kmh(), travel_cm=delta.x*fwd.x + delta.y*fwd.y,
                left_turn=(car.get_actor_rotation().yaw - yaw + 180) % 360 - 180)
    verify("W accelerates", data["speed_kmh"] > 2 and data["travel_cm"] > 25)
    verify("A steers", data["left_turn"] < -.1)
    verify("wheel turns", abs(spin) > .1 or abs(wheel.get_world_rotation().pitch - start_spin) > .1)
    yield from input_action(pc, "FarmRover")
    verify("no moving exit", pc.is_driving())
    yield from hold(.72, "Brake")
    verify("space stops", pc.get_rover_speed_kmh() == 0.)
    at = car.get_actor_location()
    direction = car.get_actor_forward_vector()
    yaw = car.get_actor_rotation().yaw
    yield from hold(.27, "PanBackward")
    yield from hold(.21, "PanBackward", "PanRight")
    back = at - car.get_actor_location()
    data.update(reverse_kmh=pc.get_rover_speed_kmh(), reverse_cm=back.x*direction.x + back.y*direction.y,
                reverse_turn=(car.get_actor_rotation().yaw - yaw + 180) % 360 - 180)
    verify("S reverses", data["reverse_kmh"] < -1 and data["reverse_cm"] > 8)
    verify("D steers in reverse", data["reverse_turn"] < -.05)
    yield from hold(.72, "Brake")
    verify("reverse stop", pc.get_rover_speed_kmh() == 0.)
    yield from input_action(pc, "FarmRover")
    yield from frames(9)
    verify("F exits", not pc.is_driving() and pc.is_first_person() and pc.get_view_target() == pawn)
    verify("safe exit", pawn.get_actor_enable_collision() and
           move.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING)
    verify("parked lights", not any(c.is_visible() for c in lamps))
    data["parked_cm"] = position(car)
    data["exit_cm"] = position(pawn)
    verify("moved from starting bay", (car.get_actor_location() - origin).length() > 10)

    # Leave the car behind for a full roadside refresh. At night the headlights
    # must work when reboarding from the actual exit spot in the original block.
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    pawn.set_actor_location(V(87000, -43200, 18000), False, True)
    state.set_editor_property("minute", 1280)
    end = clock() + 5.5
    yield from until(lambda: clock() >= end, "district refresh")
    yield from approach(V(*data["exit_cm"]) + V(0, 0, 5))
    verify("parked after return", car in vehicles(world, model) and math.dist(position(car), data["parked_cm"]) < 1)
    yield from input_action(pc, "FarmRover")
    verify("reboard", pc.is_driving() and pc.get_rover() == car)
    verify("night headlights", all(c.is_visible() for c in lamps))
    yield from photo("CabNight")
    yield from input_action(pc, "FarmRover")
    verify("second exit", not pc.is_driving())


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc = yield from begin()
    try:
        inspect_parking(world)
    except Exception:
        report["failures"]["parking"] = traceback.format_exc()
        unreal.log_error(report["failures"]["parking"])
    # Preserve results even if one type fails to spawn or strands the pilot.
    for model in MODELS:
        try:
            cars = vehicles(world, model)
            check(model + " parked on Main", bool(cars), True)
            car = cars[0]
            data = report["routes"][model] = dict(start_cm=position(car), yaw=car.get_actor_rotation().yaw)
            yield from route(world, pc, model, car, data)
            unreal.log("STREET_DRIVE " + model + " PASS")
        except Exception:
            report["failures"][model] = traceback.format_exc()
            unreal.log_error("STREET_DRIVE " + model + " " + report["failures"][model])
            if model != MODELS[-1]:
                yield from stop()
                world, pc = yield from begin()
        (output / "main-pie.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    yield from stop()
    check("all street vehicles", list(report["failures"]), [])


exec("def tick(dt):" + harness.split("def tick(dt):", 1)[1])
