"""Check held Ctrl, camera height, speed and overhead clearance in Main PIE."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root/"Tools/Traversal/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():", 1)[0])
output = root/"Saved/Crouch"
output.mkdir(exist_ok=True, parents=True)


def exercise():
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    ui = pc.get_editor_property("terminal")
    cam = pawn.get_component_by_class(unreal.CameraComponent)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    half = pawn.capsule_component.get_scaled_capsule_half_height
    sub, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
            if isinstance(s.get_outer(), unreal.LocalPlayer)]
    ctrl = unreal.find_object(pc, "FarmDescend")
    forward = unreal.find_object(pc, "FarmPanForward")
    for action, keys in ((ctrl, ["LeftControl", "RightControl"]),
                         (unreal.find_object(pc, "FarmFirstPersonView"), ["G"])):
        check(action.get_name(), sorted(k.export_text() for k in sub.query_keys_mapped_to_action(action)), keys)

    def wait(seconds):
        end = unreal.GameplayStatics.get_time_seconds(world) + seconds
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= end, "settle")

    def held(steps, *actions):
        # Keep injecting during screenshot frames too. An empty frame releases Ctrl.
        for _ in steps:
            for action in actions:
                sub.inject_input_vector_for_action(action, unreal.Vector(1, 0, 0), [], [])
            yield

    yield from input_action(pc, "FarmFirstPersonView")
    check("G enters first person", pc.is_first_person(), True)
    pawn.set_actor_location(unreal.Vector(-5300, 0, half()+6), False, True)
    boom.set_world_rotation(unreal.Rotator(pitch=-6, yaw=0, roll=0), False, True)
    yield from wait(.75)
    check("on foot", move.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING, True)
    start_at = pawn.get_actor_location()
    tall, eye, facing = half(), cam.get_world_location().z, cam.get_forward_vector()
    yield from shot(ui, "FirstStanding")
    yield from held(wait(.65), ctrl)
    low, lowered = half(), cam.get_world_location().z
    report["height_cm"] = dict(capsule_half=[tall, low], eye_world=[eye, lowered])
    check("capsule shrinks", tall-low > 10, True)
    check("eye drops", eye-lowered > 20, True)
    check("aim unchanged", (cam.get_forward_vector()-facing).length() < .01, True)
    yield from held(shot(ui, "FirstCrouched"), ctrl)
    yield from wait(.75)
    check("release restores capsule", half(), tall)
    check("eye returns", abs(cam.get_world_location().z-eye) < 1, True)

    yield from held(wait(.6), forward)
    walking = pawn.get_velocity().length()
    yield from held(wait(.6), ctrl, forward)
    creeping = pawn.get_velocity().length()
    report["speed_cm_s"] = dict(standing=walking, crouched=creeping)
    check("walk while crouched", half() == low and 0 < creeping < walking, True)
    yield from wait(.6)
    move.stop_movement_immediately()
    pawn.set_actor_location(start_at, False, True)
    yield from input_action(pc, "FarmExploreView")
    check("V enters shoulder view", pc.is_first_person(), False)
    boom.set_world_rotation(unreal.Rotator(pitch=-12, yaw=60, roll=0), False, True)
    yield from wait(.65)
    check("standing in shoulder view", half(), tall)
    yield from shot(ui, "ShoulderStanding")
    yield from held(wait(.65), ctrl)
    check("shoulder crouch", half(), low)
    yield from held(shot(ui, "ShoulderCrouched"), ctrl)
    yield from held(wait(.4), ctrl, forward, unreal.find_object(pc, "FarmSprint"))
    check("sprint stays off while crouching", pc.is_sprinting(), False)
    yield from held(shot(ui, "CrouchWalk", 0), ctrl, forward)
    move.stop_movement_immediately()
    yield from held(wait(.4), ctrl)
    start_at = pawn.get_actor_location()

    # Temporarily use a PIE pickup's query box as a ceiling midway between
    # crouched and standing clearance. Leave its visible mesh at the depot.
    cache = next(a for a in actors(world, unreal.ExpeditionCache)
                 if str(a.get_editor_property("cache_id")) == "CityWestSupply")
    roof = cache.get_component_by_class(unreal.BoxComponent)
    pos, extent = roof.get_world_location(), roof.get_unscaled_box_extent()
    channel = pawn.capsule_component.get_collision_object_type()
    response = roof.get_collision_response_to_channel(channel)
    try:
        roof.set_box_extent(unreal.Vector(85, 85, 6))
        roof.set_world_location(pawn.get_actor_location()+unreal.Vector(0, 0, tall+6), False, True)
        roof.set_collision_response_to_channel(channel, unreal.CollisionResponseType.ECR_BLOCK)
        yield from wait(.5)
        check("roof blocks standing after release", half(), low)
        yield from held(until(lambda: half() == tall, "walk clear of roof", 5), forward)
        check("stands automatically outside", (pawn.get_actor_location()-start_at).length() > 85, True)
    finally:
        roof.set_collision_response_to_channel(channel, response)
        roof.set_world_location(pos, False, True)
        roof.set_box_extent(extent)
    yield from stop()


exec("def tick(dt):"+harness.split("def tick(dt):", 1)[1])
