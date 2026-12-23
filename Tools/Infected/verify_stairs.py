"""Main PIE. A natural Runner follows the survivor up a Brooklyn switchback.

ASHFARM_STAIRS_DESCEND=1 also walks back down. ASHFARM_ROVER_QUIT=1 exits
the dedicated editor after writing Saved/InfectedStairs/main-pie.json.
"""
from pathlib import Path
import sys
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():", 1)[0])
output = root / "Saved/InfectedStairs"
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
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    half = pawn.capsule_component.get_scaled_capsule_half_height()
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    vec = unreal.Vector
    sys.path.insert(0, str(root / "Tools/M04/Warehouse"))
    try:
        import ny_storeys
        house = next(b for b in ny_storeys.read() if b["kind"] == 0 and b["name"] == "Brooklyn / Purifier"
                     and math.dist(b["stops"][0][1:3], (60906, 18076)) < 2)
    finally:
        sys.path.pop(0)
    ground, upper = house["stops"][:2]
    _, ox, oy, low, depth, _, _ = ground
    high = upper[3]
    mid = (low + high) / 2
    angle = math.radians(house["yaw"])
    c, s = math.cos(angle), math.sin(angle)

    def point(x, y, z):
        return vec(ox + x*c - y*s, oy + x*s + y*c, z)

    def local(p, offset=0):
        dx, dy = p.x - ox, p.y - oy
        return [round(a, 2) for a in (c*dx + s*dy, -s*dx + c*dy, p.z - offset)]

    # Acquire a real street spawn, then move both fixtures once. No scripted
    # aggro, navigation, movement or damage is applied to the Runner.
    pawn.set_actor_location(vec(58000, -52800, 105), False, True)

    def runners():
        return [e for e in actors(world, unreal.CityInfected)
                if not e.is_raider() and not e.is_dead() and str(e.get_variant()) == "Runner"]

    yield from until(runners, "natural street Runner", 60)
    runner = runners()[0]
    report["fixture"] = dict(actor=runner.get_name(), building=house["name"], yaw=house["yaw"],
                             stops=[ground, upper], spawn=str(runner.get_spawn_point()))
    pawn.set_actor_location(point(-350, -60, low + half + 3), False, True)
    runner.set_actor_location(point(-depth/2 + 60, 0, low + 1.5), False, True)
    runner.set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=house["yaw"]), True)
    boom.set_world_rotation(unreal.Rotator(roll=0, pitch=0, yaw=house["yaw"] + 180), False, True)
    history = report["samples"] = []
    started = unreal.GameplayStatics.get_time_seconds(world)

    def record():
        t = unreal.GameplayStatics.get_time_seconds(world) - started
        xyz = local(runner.get_actor_location())
        history.append(dict(t=round(t, 3), player=local(pawn.get_actor_location(), half),
                            runner=xyz, action=str(runner.get_action())))
        x, y, z = xyz
        # The partition runs from -121.5 to 135.5. A 29 cm radius Runner
        # must turn clear of its ends and stay between the two side walls.
        if -120 <= x <= 135:
            if not 30 <= abs(y) <= 90:
                raise AssertionError(f"Runner crossed a stair wall at {xyz}")
            rise = (mid - low) * (x + 120) / 254
            floor = low + rise if y < 0 else high - rise
            if abs(z - floor) > 15:
                raise AssertionError(f"Runner off ramp at {xyz}, floor {floor}")
        if len(history) > 1:
            a, b, _ = history[-2]["runner"]
            if b*y < 0:
                cross = a + (x-a)*b/(b-y)
                if -147 < cross < 161:
                    raise AssertionError(f"Runner cut through divider at {cross}")

    def walk(x, y, height):
        target = point(x, y, height)
        deadline = time.monotonic() + 18
        while True:
            p = pawn.get_actor_location()
            dx, dy = target.x - p.x, target.y - p.y
            length = math.hypot(dx, dy)
            if length < 10:
                break
            if time.monotonic() > deadline:
                raise TimeoutError(f"Player blocked heading to {(x,y)} at {local(p, half)}")
            pawn.add_movement_input(vec(dx/length, dy/length, 0), min(1., max(.23, length/85)), True)
            yield
        move.stop_movement_immediately()
        check(f"player landing {x},{y},{height}", abs(p.z - half - height) < 16, True)

    def chase(up):
        start, finish, side = (low, high, -60) if up else (high, low, 60)
        tag = "up" if up else "down"
        first = len(history)
        yield from walk(-195, side, start)
        yield from walk(192, side, mid)
        yield from walk(192, -side, mid)
        yield from walk(-195, -side, finish)
        if up:
            # Look back down the return flight. Keep recording both feet
            # throughout the capture without pausing or moving the attacker.
            eye = pawn.get_actor_location() + vec(0, 0, 66)
            boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(
                eye, point(10, -side, (mid+high)/2 + 96)), False, True)
            yield from shot(pc.get_editor_property("terminal"), "ReturnFlight")
        yield from walk(-610, -side, finish)

        def arrived():
            x, y, z = local(runner.get_actor_location())
            return x < -170 and abs(z - finish) < 15

        yield from until(arrived, f"Runner never reached {tag} landing", 22)
        record()
        path = [r["runner"] for r in history[first:]]
        # Verify both runs and the two halves of the turn in sequence.
        i = 0
        for stage, sign, landing in (("first ramp", side, False), ("turn in", side, True),
                                     ("turn out", -side, True), ("second ramp", -side, False)):
            i = next((j for j in range(i, len(path)) if path[j][1]*sign > 0 and
                      ((path[j][0] > 160 and abs(path[j][2]-mid) < 15) if landing
                       else -85 < path[j][0] < 105)), -1)
            check(f"{tag} {stage}", i >= 0, True)
            i += 1
        check(tag + " same living Runner", not runner.is_dead() and
              runner.get_name() == report["fixture"]["actor"], True)

    def trial():
        yield from until(lambda: str(runner.get_action()) == "Pursue", "visual contact", 8)
        sight = unreal.SystemLibrary.line_trace_single(
            world, runner.get_actor_location() + vec(0, 0, 134), pawn.get_actor_location(),
            unreal.TraceTypeQuery.ECC_VISIBILITY, False, [pawn, runner], unreal.DrawDebugTrace.NONE, False)
        check("unobstructed opening", not sight or not sight.to_dict()["blocking_hit"], True)
        yield from chase(True)
        if os.environ.get("ASHFARM_STAIRS_DESCEND") == "1":
            yield from chase(False)

    for _ in trial():
        record()
        yield
    yield from stop()


exec("def tick(dt):" + harness.split("def tick(dt):", 1)[1])
