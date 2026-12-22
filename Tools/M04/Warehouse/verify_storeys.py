"""Rendered Main PIE regression. Run with PIE stopped, as for verify_look.py.

Walk the Brooklyn staircase in both directions. Exercise the real interact
binding and terminal on each lift. ASHFARM_LOOK_QUIT=1 exits a dedicated
editor after writing Saved/Storeys/main-pie.json and the viewport captures.
"""
from pathlib import Path
import sys
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/Storeys"
report.update(routes={}, failures={})


def samples():
    sys.path.insert(0, str(root / "Tools/M04/Warehouse"))
    try:
        import ny_storeys
        city = sorted(ny_storeys.read(), key=lambda b: math.hypot(*b["stops"][0][1:3]))
    finally:
        sys.path.pop(0)
    stairs = next(b for b in city if b["kind"] == 0 and b["name"] == "Brooklyn / Lounge"
                  and math.dist(b["stops"][0][1:3], (4036, 6417)) < 2)
    check("Brooklyn test storeys", len(stairs["stops"]), 4)
    yield "Brooklyn", stairs, None
    # Choose separate stops on the same floor of a rotated two-wing house.
    wing = next(b for b in city if b["kind"] == 1 and abs(b["yaw"]) > 1
                and len(b["stops"]) > b["stops"][-1][0])
    pair = next(i for i, p in enumerate(wing["stops"][1:]) if p[0] == wing["stops"][i][0])
    yield "WingA", wing, pair
    yield "WingB", wing, pair + 1
    for label, name in (("Office", "Downtown Office"), ("Empire", "Empire State"),
                        ("Trade", "One World Trade"), ("Chrysler", "Chrysler"), ("Flatiron", "Flatiron"),
                        ("Times", "Times Square"), ("Hospital", "Hospital"), ("School", "School"),
                        ("Station", "Station"), ("Fire", "Fire Station"), ("Terminal", "JFK Terminal")):
        b = next(b for b in city if b["name"] == name)
        yield label, b, len(b["stops"]) - 1


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    trials = list(samples())
    sys.path.insert(0, str(root / "Tools/M04/Warehouse"))
    try:
        import storey_clearance
        report["clearance"] = storey_clearance.inspect(editor.get_editor_world())
        unreal.log("STOREY_CLEARANCE " + str(report["clearance"])[:650])
    finally:
        sys.path.pop(0)
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 150)
    for actor in actors(world, unreal.Actor):
        if actor.get_class().get_name() in ("CityInfectedDirector", "CitySiegeDirector", "NightWatch"):
            actor.set_actor_tick_enabled(False)
    state.set_editor_property("minute", 705)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    half = pawn.capsule_component.get_scaled_capsule_half_height()
    ui = pc.get_editor_property("terminal")
    vec = unreal.Vector

    def feet():
        p = pawn.get_actor_location()
        return [round(p.x, 1), round(p.y, 1), round(p.z - half, 1)]

    def face(degrees, pitch=0):
        boom.set_world_rotation(unreal.Rotator(roll=0, pitch=pitch, yaw=yaw+degrees), False, True)

    def photo(name, angle=None, pitch=-7):
        if angle is not None:
            face(angle, pitch)
            ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
        yield from frames(20)
        ui.command("Capture")
        (root / "Saved/Greyline.png").replace(output / (name + ".png"))
        ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        report["screenshots"].append(name + ".png")
        unreal.log("STOREY_CAPTURE " + name)

    def point(stop, x, y):
        return stop[1] + x*c - y*s, stop[2] + x*s + y*c

    def grounded():
        return move.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING

    def verify_position(stage, xy, height, tolerance=18):
        here = feet()
        data["points"].append(dict(stage=stage, feet=here, target=[*xy, height]))
        if math.dist(here[:2], xy) > tolerance or abs(height - here[2]) > 16 or not grounded():
            raise AssertionError(f"{label} {stage} feet {here}, expected {xy} at {height}")

    def walk(stop, x, y, stage, height=None):
        xy = point(stop, x, y)
        data["goal"] = [stage, *xy]
        p = pawn.get_actor_location()
        face(math.degrees(math.atan2(xy[1]-p.y, xy[0]-p.x)) - yaw)
        # Slow down at each turn so a slow viewport cannot carry the capsule
        # over the edge of the 118 cm half-landing or into the next flight.
        deadline = time.monotonic() + 16
        best, stalled = float("inf"), time.monotonic()
        while True:
            p = pawn.get_actor_location()
            dx, dy = xy[0]-p.x, xy[1]-p.y
            length = math.hypot(dx, dy)
            if length < 9:
                break
            if length < best - 2:
                best, stalled = length, time.monotonic()
            if time.monotonic() > deadline or time.monotonic() - stalled > 3:
                raise TimeoutError(f"{label} {stage} blocked at {feet()} moving to {xy}")
            pawn.add_movement_input(vec(dx/length, dy/length, 0), min(1., max(.23, length/95)), True)
            yield
        move.stop_movement_immediately()
        yield from frames(4)
        yield from until(grounded, stage + " landing", 3)
        verify_position(stage, xy, stop[3] if height is None else height)
        del data["goal"]

    def visit_room(stop, tag, side=-1, stairs=False, rear=False):
        # Walk through the first doorway and past its jambs. This catches
        # shelves or desks that block a room despite a clear central landing.
        depth, width = stop[4:6]
        hall = 240 if stairs else 205
        bays = max(1, math.floor((depth-32)/505+.5))
        x = -(depth-32)*.5*(1-1/bays)
        reach = width*.5-hall-27
        if reach < 210 or (depth-32)/bays<275:
            if depth<760:
                yield from walk(stop, -60, 0, tag+" open plan")
                yield from photo(tag, 90*side, -12)
            return
        if rear:
            assert bays>=2 and not stairs
            x = -x
            yield from walk(stop, -70, side*142, tag+" turn")
            yield from walk(stop, x, side*142, tag+" behind lift")
        else:
            yield from walk(stop, x, 0, tag+" door")
        yield from walk(stop, x, side*(hall+min(113,max(60,reach-155))), tag+" inside")
        if 700 < reach < 1350:
            yield from walk(stop, x, side*(hall+reach-485), tag+" desk")
        yield from photo(tag, 90*side, -12)
        if rear:
            yield from walk(stop, x, side*142, tag+" out")
            yield from walk(stop, -70, side*142, tag+" pass")
            yield from walk(stop, -110, 0, tag+" return")
        else:
            yield from walk(stop, x, 0, tag+" out")

    def stairs():
        entry = -ground[4]/2
        yield from photo("Entrance", 0, 0)
        yield from walk(ground, entry+105, 0, "threshold")
        yield from walk(ground, -260, -60, "corridor")
        yield from photo("Stairs", 3, 6)
        for lower, upper in zip(stops, stops[1:]):
            n = str(upper[0])
            yield from walk(lower, -170, -60, "start "+n)
            yield from walk(lower, 192, -60, "halfway up "+n, (lower[3]+upper[3])/2)
            yield from walk(lower, 192, 60, "turn up "+n, (lower[3]+upper[3])/2)
            yield from walk(upper, -195, 60, "arrive "+n)
            if upper[0] == 2:
                yield from photo("SecondRight", 148)
                yield from visit_room(upper, "SecondLounge", -1, True)
                yield from visit_room(upper, "SecondAnnex", 1, True)
            yield from walk(upper, -195, -60, "cross "+n)
            if upper[0] == 2:
                yield from photo("SecondLeft", -145)
            if upper == stops[-1]:
                yield from photo("Top", -143)
                yield from visit_room(upper, "TopRoom", 1, True)
                yield from walk(upper, -195, -60, "top return")
                yield from photo("TopLanding", 20, -22)
        for upper, lower in zip(stops[:0:-1], stops[-2::-1]):
            n = str(lower[0])
            yield from walk(upper, -195, 60, "return "+n)
            yield from walk(upper, 192, 60, "halfway down "+n, (lower[3]+upper[3])/2)
            yield from walk(upper, 192, -60, "turn down "+n, (lower[3]+upper[3])/2)
            yield from walk(lower, -195, -60, "descend "+n)
        yield from walk(ground, entry+105, 0, "exit hall")
        yield from walk(ground, entry-212, 0, "street", 10.6)

    def ride(i):
        stop = stops[i]
        yield from input_action(pc, "FarmInteract")
        check(label + " E", str(ui.get_page()), "CityLift")
        if label == "Empire" and i==len(stops)-1:
            yield from photo("LiftPanel")
        ui.command("TestClick_Storey"+str(i))
        yield from frames(12)
        check(label + " close panel", str(ui.get_page()), "None")
        yield from until(grounded, label + " lift exit", 3)
        verify_position(f"stop {i} level {stop[0]}", stop[1:3], stop[3])
        check(label+" faces out", abs((boom.get_world_rotation().yaw-yaw)%360-180)<1, True)

    def lift(index):
        verify_position("lobby", ground[1:3], ground[3])
        if label == "Office":
            yield from walk(ground, -111, 0, "lift approach")
            yield from photo("LiftEntrance", 0, 4)
            yield from walk(ground, 0, 0, "enter pad")
        yield from ride(index)
        # Ride fades the camera in for 0.38 game seconds.
        fade = unreal.GameplayStatics.get_time_seconds(world) + .4
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= fade, "fade", 5)
        yield from photo(label, 180)
        # Walk away from the pad and back before using the upper call button.
        floor = stops[index]
        yield from walk(floor, -min(110., floor[4]*.22), 0, "room")
        if label in ("Office", "Hospital", "School", "Empire", "Station", "Times", "Terminal"):
            yield from visit_room(floor, label+"Room")
            yield from walk(floor, -110, 0, "outside cab")
            if label in ("Office", "School"):
                yield from visit_room(floor, label+"Rear", 1, rear=True)
            yield from photo(label+"Pad", 0, 1)
        yield from walk(floor, 0, 0, "back to lift")
        if label in ("Empire","Trade"):
            yield from ride(len(stops)//2)
        yield from ride(0)

    for label, b, index in trials:
        stops, yaw = b["stops"], b["yaw"]
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        ground = stops[0]
        data = report["routes"][label] = dict(building=b["name"], yaw=yaw, index=index, points=[])
        try:
            if str(ui.get_page()) != "None":
                ui.command("Close")
            ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
            move.stop_movement_immediately()
            start_xy = point(ground, -ground[4]/2-212, 0) if index is None else ground[1:3]
            pawn.set_actor_location(vec(*start_xy, ground[3]+100), False, True)
            move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
            face(0)
            yield from frames(18)
            if index is None:
                yield from stairs()
            else:
                yield from lift(index)
            unreal.log("STOREY_PASS " + label)
        except Exception:
            data.update(stopped_at=feet(), page=str(ui.get_page()))
            report["failures"][label] = traceback.format_exc()
            unreal.log_error("STOREY_FAIL " + label + " " + report["failures"][label])
        (output / "main-pie.json").write_text(json.dumps(report, indent=2), encoding="utf8")
    yield from stop()
    check("all storey routes", list(report["failures"]), [])
    check("district clearance", report["clearance"]["blocked"], 0)


exec(look[look.index("def tick(_dt):"):])
