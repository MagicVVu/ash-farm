"""MotorAudio. Board all nine models and check their real engine, impact and gun events."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():", 1)[0])
output = root / "Saved/MotorAudio"
output.mkdir(parents=True, exist_ok=True)
report.update(vehicles={})


def exercise():
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    audio, = [s for s in unreal.ObjectIterator(unreal.AshFarmFoley) if s.get_outer() == world]
    yield from until(audio.is_ready, "vehicle sounds loaded", 45)
    for actor in actors(world, unreal.Actor):
        if actor.get_class().get_name() in ("CityInfectedDirector", "CitySiegeDirector", "NightWatch"):
            actor.set_actor_tick_enabled(False)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    yield from input_action(pc, "FarmFirstPersonView")
    check("parked fleet silent", str(audio.get_engine_cue()), "None")

    def fleet(model):
        vehicles = [car for car in actors(world, unreal.GreylineRover)
                    if str(car.get_vehicle_type()).casefold() == model.casefold()]
        return sorted(vehicles, key=lambda v: v.get_actor_location().length())

    # The first road bike may spawn on a bend or immediately behind a parked vehicle.
    # Repeat the truck test on the same flat departure lane with the real bike.
    truck = fleet("Truck")[0]
    test_lane = truck.get_actor_transform()
    bike = fleet("Bike")[0]
    parked = bike.get_actor_transform()
    # Approach the bus by its front folding door. Try both sides at a blocked kerb.
    for model, door, span in (("Truck", 0, 200), ("Bike", 0, 135), ("Tank", 0, 226), ("Vtol", 0, 364),
                              ("Taxi", 20, 175), ("Police", 20, 175), ("Sedan", 20, 175),
                              ("Bus", 380, 206), ("Van", 86, 175)):
        selected = None
        if model == "Bike":
            truck.set_actor_location(truck.get_actor_location() + unreal.Vector(0, 0, 1500), False, True)
            bike.set_actor_transform(test_lane, False, True)
        for car in ([bike] if model == "Bike" else fleet(model)[:5]):
            for side in (1, -1):
                pos = car.get_actor_location() + car.get_actor_forward_vector()*door
                pos += car.get_actor_right_vector()*(side*span) + unreal.Vector(0, 0, 115)
                pawn.set_actor_location(pos, False, True)
                move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
                yield from frames(12)
                if pc.can_enter_rover() and pc.get_rover() == car:
                    selected = car
                    break
            if selected:
                break
        check(model + " door", bool(selected), True)
        vehicle = selected
        yield from input_action(pc, "FarmRover")
        check(model + " aboard", pc.is_driving() and pc.get_rover() == vehicle, True)
        check(model + " ignition", audio.get_play_count(model + "Start"), 1)
        check(model + " idle loop", str(audio.get_engine_cue()).casefold(), (model + "Loop").casefold())
        check(model + " idle surge", audio.get_play_count(model + "Boost"), 0)
        if model == "Truck":
            yield from input_action(pc, "FarmFirstPersonView")
            yield from input_action(pc, "FarmFirstPersonView")
            check("camera changes keep one ignition", audio.get_play_count("TruckStart"), 1)
        # Use the same fixed driving steps as the motor pool regression. One trigger pull
        # counts once even for the aircraft's automatic gun.
        air = model == "Vtol"
        armed = air or model == "Tank"
        for step in range(24):
            vehicle.set_flight_and_fire(1. if air else 0., armed and step == 0)
            vehicle.drive(1./60., 0. if air else 1., 0., False)
        check(model + " moving", vehicle.get_height_meters() > .5 if air else pc.get_rover_speed_kmh() > 1., True)
        check(model + " one throttle burst", audio.get_play_count(model + "Boost"), 1)
        if armed:
            check(model + " gun fired", vehicle.get_shots_fired(), 1)
            check(model + " gun cue", audio.get_play_count(model + "Fire"), 1)
        if air:
            yield from input_action(pc, "FarmRover")
            check("cannot park midair", pc.is_driving(), True)
            check("failed exit keeps engine running", audio.get_play_count("VtolStop"), 0)
        if model == "Truck":
            # Move a parked taxi into this PIE instance's driveway. Only hull sweeps
            # may generate the impact. Keep pressing against it after the first hit.
            obstacle = fleet("Taxi")[0]
            original = obstacle.get_actor_transform()
            point = vehicle.get_actor_location() + vehicle.get_actor_forward_vector()*735
            obstacle.set_actor_location_and_rotation(point, vehicle.get_actor_rotation(), False, True)
            hits = audio.get_play_count("MetalCrash")
            try:
                for _ in range(125):
                    vehicle.drive(1./60., 1., 0., False)
                check("collision stops truck", pc.get_rover_speed_kmh(), 0.)
                check("single metal impact", audio.get_play_count("MetalCrash") - hits, 1)
            finally:
                obstacle.set_actor_transform(original, False, True)
        for _ in range(120 if air else 40):
            vehicle.set_flight_and_fire(-1. if air else 0., False)
            vehicle.drive(1./60., 0., 0., True)
        check(model + " braked", pc.get_rover_speed_kmh(), 0.)
        check(model + " still running", str(audio.get_engine_cue()).casefold(), (model + "Loop").casefold())
        yield from input_action(pc, "FarmRover")
        check(model + " parked", pc.is_driving(), False)
        check(model + " ignition off", audio.get_play_count(model + "Stop"), 1)
        yield from until(lambda: str(audio.get_engine_cue()) == "None", "stop " + model, 3)
        if model == "Bike":
            bike.set_actor_transform(parked, False, True)
            truck.set_actor_transform(test_lane, False, True)
        report["vehicles"][model] = {event: audio.get_play_count(model + event)
                                     for event in ("Start", "Boost", "Stop")}
    yield from stop()


exec("def tick(dt):" + harness.split("def tick(dt):", 1)[1].replace("ROVER_PIE", "MOTOR_AUDIO_PIE"))
