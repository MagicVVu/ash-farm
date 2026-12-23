"""Main PIE. Photograph the Empire State serpent, evade, take venom and return fire.

Run with ASHFARM_INTEGRATION_SUITES=Serpent. The camera rig and starting marks
are temporary. No damage injection, forced enemy action or health overrides.
"""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
siege = (root / "Tools/CitySiege/verify_main.py").read_text(encoding="utf-8-sig")
exec(siege.split("\ndef encounter(", 1)[0])
output = root / "Saved/CitySiege/Serpent"
report["frames"] = {}
report["stages"] = []


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    scene = unreal.GameplayStatics
    state = scene.get_game_state(world)
    state.set_editor_property("minute", 712)
    yield from until(lambda: state.get_editor_property("minute") > 712, "daylight", 15)
    serpents = actors(world, unreal.TowerSerpent)
    check("one tower guardian", len(serpents), 1)
    snake = serpents[0]
    pawn = scene.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    kit = pc.get_expedition_loadout()
    ui = pc.get_editor_property("terminal")
    vec = unreal.Vector
    up = vec(0, 0, 68)

    def clock():
        return scene.get_time_seconds(world)

    def phase():
        return str(snake.get_action())

    def xyz(p):
        return [round(n, 2) for n in (p.x, p.y, p.z)]

    def aim(target):
        eye = pawn.get_actor_location() + boom.get_editor_property("target_offset")
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, target), False, True)

    def wait(seconds):
        end = clock() + seconds
        yield from until(lambda: clock() >= end, "advance encounter clock", 25)

    def stage(label):
        report["stages"].append(dict(label=label, seconds=round(clock(), 3), phase=phase(),
                                     player=kit.get_health(), serpent=snake.get_health(),
                                     poisoned=snake.is_poisoned(), rounds=kit.get_ammo(),
                                     player_cm=xyz(pawn.get_actor_location()),
                                     skull_cm=xyz(snake.get_aim_point()), lock_cm=xyz(snake.get_target_point())))

    def capture(name):
        stage(name)
        report["frames"][name + ".png"] = report["stages"][-1]
        yield from shot(pc, name)
        unreal.log("SERPENT " + name + " " + phase())

    def await_phase(expected):
        deadline = time.monotonic() + 24
        while phase() != expected:
            if time.monotonic() >= deadline:
                stage("waiting for " + expected)
                raise TimeoutError(f"Expected {expected}, got {report['stages'][-1]}")
            yield

    check("asleep at the farm", phase(), "Dormant")
    check("fresh serpent", snake.get_health(), snake.get_max_health())
    check("fresh player", kit.get_health(), 100.)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    # Same fixture as the existing infected tests. Preserve collision, turn off
    # gravity only. Enabling the player's jetpack would confer flight immunity.
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    crate = next(a for a in actors(world, unreal.ExpeditionCache)
                 if str(a.get_editor_property("cache_id")) == "FarmArmory")
    center = crate.get_actor_bounds(True)[0]
    pawn.set_actor_location(center + vec(-165, 0, 65), False, True)
    aim(center)
    yield from frames(7)
    yield from input_action(pc, "FarmSelect")
    yield from wait(.8)
    check("armory adds 60 carbine rounds", kit.get_ammo(), 150)
    check("assign carbine to B", kit.assign_slot(1, unreal.FieldWeapon.RIFLE), True)
    yield from input_action(pc, "FarmGear2")
    check("carbine equipped", kit.get_weapon_name(), "Carbine")
    check("loaded magazine", kit.get_magazine() > 0, True)

    # Keep the player outside the aggro volume for the exterior shots. Only
    # move the camera component. Restore both the native HUD and the real eye
    # height before any interactions, including all combat photographs.
    tower = snake.get_actor_location()
    head = snake.get_aim_point()
    pawn.set_actor_location(tower + vec(-14800, -10800, 14500), False, True)
    ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
    unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
    cam=pawn.get_component_by_class(unreal.CameraComponent)
    cam.set_absolute(True,True,False)
    try:
        for name, eye, target in (
                ("Tower", tower+vec(-12700,-13400,14300), tower+vec(0,0,8200)),
                ("Spire", tower+vec(-15150,1200,9500), tower+vec(0,-1200,9000)),
                ("Coils", tower+vec(-7200,-6400,9300), tower+vec(0,0,7700)),
                ("Plaza", tower+vec(-7190,-1120,214), head+vec(1000,175,700)),
                ("Hood", head+vec(-2110,-1840,500), head+vec(510,250,160)),
                ("Portrait", head+vec(-1090,1090,-140), head)):
            cam.set_world_location_and_rotation(eye,unreal.MathLibrary.find_look_at_rotation(eye,target),False,True)
            yield from frames(26)
            yield from capture(name)
    finally:
        cam.set_absolute(False,False,False)
        cam.set_relative_location_and_rotation(vec(0,0,0),unreal.Rotator(),False,True)
        ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
    yield from frames(5)
    check("combat still in first person",pc.is_first_person(),True)
    check("combat clock",snake.is_actor_tick_enabled(),True)
    check("portrait leaves boss asleep", phase(), "Dormant")

    # On foot in the plaza. Start just above pavement and let gravity settle
    # the capsule, then use normal walking speed to evade the marked position.
    for mark in ((82100,-41920,152), (82900,-42200,152), (81600,-41300,152)):
        pawn.set_actor_location(vec(*mark), False, True)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        aim(snake.get_aim_point())
        end = clock() + 2.3
        yield from until(lambda: phase() == "Windup" or clock() >= end, "watch street")
        stage("street approach")
        if phase() == "Windup":
            break
    check("attack from the street", phase(), "Windup")
    check("on foot", movement.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING, True)
    origin = pawn.get_actor_location()
    pavement = snake.get_target_point()
    check("mark on pavement", 40 < origin.z - pavement.z < 160, True)
    aim(snake.get_aim_point())
    yield from frames(3)
    yield from capture("Street")
    while phase() == "Windup" and (pawn.get_actor_location() - origin).length() < 660:
        pawn.add_movement_input(vec(0, 1, 0), 1., True)
        yield
    aim(pavement)
    yield from frames(3)
    yield from capture("Ring")
    yield from await_phase("Recover")
    yield from wait(.17)
    yield from capture("Pool")
    check("walk clear of spill", (pawn.get_actor_location() - pavement).length() > 320, True)
    check("no damage on street", kit.get_health(), 100.)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    pawn.set_actor_location(tower + vec(-14800, -10800, 14500), False, True)
    yield from await_phase("Dormant")

    # Approach along a clear sightline in the canyon. If world geometry blocks
    # one approach, test another before any attack has locked on.
    for mark in ((82500,-40800,1910), (81800,-42350,3710), (82900,-42500,3310)):
        pawn.set_actor_location(vec(*mark), False, True)
        aim(snake.get_aim_point())
        end = clock() + 2.3
        yield from until(lambda: phase() == "Windup" or clock() >= end, "acquire player")
        stage("approach")
        if phase() == "Windup":
            break
    check("real attack triggered", phase(), "Windup")
    locked = snake.get_target_point()
    aim(snake.get_aim_point())
    yield from frames(2)
    yield from capture("Windup")
    # Use swept movement, not a teleport, to cross the projected danger ring.
    origin = pawn.get_actor_location()
    while phase() == "Windup" and (pawn.get_actor_location() - origin).length() < 790:
        pawn.add_movement_input(vec(0, 1, 0), 1., True)
        yield
    movement.stop_movement_immediately()
    aim(snake.get_aim_point())
    yield from await_phase("Spit")
    check("venom keeps original target", xyz(snake.get_target_point()), xyz(locked))
    check("escaped ring", (locked-pawn.get_actor_location()).length() > 400, True)
    yield from wait(.15)
    yield from capture("Spit")
    aim(locked)
    yield from await_phase("Recover")
    yield from wait(.34)
    yield from capture("Dodge")
    yield from wait(1.65)
    check("dodge avoids impact and pool", [kit.get_health(), snake.is_poisoned()], [100., False])

    # Stay still on the second lock to measure direct damage separately from
    # each poison tick. The enemy owns its own game timer and damage dispatch.
    aim(snake.get_aim_point())
    yield from await_phase("Windup")
    yield from wait(.82)
    aim(snake.get_aim_point())
    yield from capture("Fangs")
    yield from await_phase("Spit")
    yield from wait(.24)
    yield from capture("Venom")
    yield from await_phase("Recover")
    yield from until(snake.is_poisoned, "standing in venom", 4)
    check("venom impact", kit.get_health(), 74.)
    yield from capture("Impact")
    for expected in (68., 62., 56.):
        yield from until(lambda: kit.get_health() <= expected, "poison tick", 7)
        check("poison tick", kit.get_health(), expected)
        stage("poison " + str(expected))
        if expected == 68.:
            yield from capture("Poisoned")
    check("poison expires", snake.is_poisoned(), False)
    yield from input_action(pc, "FarmHeal")
    check("medkit restores 40 HP", kit.get_health(), 96.)
    # FarmSelect starts only on the press edge. Let the hand put the kit away
    # before holding the trigger, or that edge is consumed by the heal pose.
    yield from wait(1.12)

    # Track the animated hit volume through charge and recoil. Hold the actual
    # first-person trigger, allowing the normal empty-magazine reload to run.
    system, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
               if isinstance(s.get_outer(), unreal.LocalPlayer)]
    trigger = unreal.find_object(pc, "FarmSelect")
    initial_rounds = kit.get_ammo()
    deadline = time.monotonic() + 55
    while not snake.is_repelled():
        if time.monotonic() >= deadline or kit.is_downed() or kit.get_ammo() == 0:
            stage("combat stalled")
            raise AssertionError(f"Carbine failed to repel serpent: {report['stages'][-1]}")
        aim(snake.get_aim_point())
        system.inject_input_vector_for_action(trigger, vec(1, 0, 0), [], [])
        yield
        if snake.get_health() < snake.get_max_health() and "Counterfire.png" not in report["frames"]:
            check("carbine consumes ammo", kit.get_ammo() < initial_rounds, True)
            yield from capture("Counterfire")
        if kit.is_reloading() and "Reload.png" not in report["frames"]:
            yield from capture("Reload")
    check("defeat phase", phase(), "Repelled")
    check("serpent health exhausted", snake.get_health(), 0.)
    check("defeat clears poison", snake.is_poisoned(), False)
    check("carbine reloaded", "Reload.png" in report["frames"], True)
    remaining_hp = kit.get_health()
    yield from wait(2.2)
    aim(snake.get_aim_point())
    yield from frames(5)
    yield from capture("Repelled")
    check("no post-defeat damage", kit.get_health(), remaining_hp)
    yield from stop()


exec(siege[siege.index("def tick(dt):"):].replace("CITY_SIEGE_PIE", "SERPENT_PIE")
     .replace("ASHFARM_SIEGE_QUIT", "ASHFARM_SERPENT_QUIT"))
