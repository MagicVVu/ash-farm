"""Exercise weapon hits, pane occlusion and streaming in rendered Main PIE."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/PaneChecks"


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 150)
    yield from frames(30)
    state.set_editor_property("minute", 695)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    kit = pc.get_expedition_loadout()
    windows = next(s for s in unreal.ObjectIterator(unreal.FarmWindowSystem) if s.get_outer() == world)
    check("clean session", windows.broken_count(), 0)
    subsystem, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                  if isinstance(s.get_outer(), unreal.LocalPlayer)]
    bindings = {key.export_text(): action.get_name() for action in unreal.ObjectIterator(unreal.InputAction)
                if action.get_outer() == pc for key in subsystem.query_keys_mapped_to_action(action)}
    check("left mouse fires or interacts", bindings.get("LeftMouseButton"), "FarmSelect")
    check("H only heals", bindings.get("H"), "FarmHeal")
    check("E interacts", bindings.get("E"), "FarmInteract")
    # An overhead click can open a modal farm panel depending on the mouse
    # position. Verify the idle state before entering first person instead.
    check("no damage in overhead mode", windows.broken_count(), 0)
    check("no overhead attack", kit.get_shot_serial(), 0)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    pawn.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    ui = pc.get_editor_property("terminal")
    ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
    vec = unreal.Vector
    failures = []

    # Collect the real locker with the current interact binding.
    # Wait for the pickup animation to release the trigger before firing.
    locker = next(a for a in actors(world, unreal.ExpeditionCache)
                  if str(a.get_editor_property("cache_id")) == "FarmArmory")
    center = locker.get_actor_bounds(True)[0]
    for dx, dy in ((-245, 0), (-210, -100), (245, 0), (0, 245), (0, -245)):
        pawn.set_actor_location(center + vec(dx, dy, 90), False, True)
        eye = pawn.get_actor_location() + vec(0, 0, 68)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, center), False, True)
        yield from frames(8)
        hit = pc.trace_farm_actor()
        if hit and locker.get_path_name() + "." in hit.export_text():
            break
    else:
        raise AssertionError("No line of sight to the armory")
    yield from input_action(pc, "FarmInteract")
    end = unreal.GameplayStatics.get_time_seconds(world) + .8
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= end, "finish pickup")
    check("armory adds 60 carbine rounds", kit.get_ammo(), 150)
    check("assign carbine to B", kit.assign_slot(1, unreal.FieldWeapon.RIFLE), True)
    check("pickup never fires", kit.get_shot_serial(), 0)
    yield from input_action(pc, "FarmGear2")
    check("carbine equipped", kit.get_weapon_name(), "Carbine")
    check("loaded magazine", kit.get_magazine() > 0, True)

    def expect(label, actual, expected=True):
        unreal.log(f"GLAZING_CHECK {label} {actual} expected {expected}")
        try:
            check(label, actual, expected)
        except AssertionError:
            failures.append(label)

    def pose(eye, aim):
        p = vec(*eye)
        pawn.set_actor_location(p - vec(0, 0, 68), False, True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(p, vec(*aim)), False, True)
        yield from frames(35)

    def attack(label, weapon="Carbine"):
        serial, rounds = kit.get_shot_serial(), kit.get_ammo()
        expect(label + " weapon", kit.get_weapon_name(), weapon)
        yield from input_action(pc, "FarmSelect")
        expect(label + " single attack", kit.get_shot_serial(), serial + 1)
        expect(label + " ammunition", kit.get_ammo(), rounds - int(weapon == "Carbine"))
        if weapon == "Rocket launcher":
            expect(label + " rocket spent", kit.get_magazine(), 0)
            yield from until(lambda: not kit.has_rocket_in_flight(), "rocket impact")

    def photo(name):
        yield from frames(2)
        ui.command("Capture")
        (root / "Saved/Greyline.png").replace(output / (name + ".png"))
        report["screenshots"].append(name)

    def probe(center):
        p = vec(*center)
        return windows.strike(p - vec(14, 14, 0), p + vec(14, 14, 0), pawn, True)

    def blocks_pawn(center):
        p = vec(*center)
        hit = unreal.SystemLibrary.line_trace_single_by_profile(
            world, p-vec(14,0,0), p+vec(14,0,0), "Pawn", False, [pawn], unreal.DrawDebugTrace.NONE, False)
        return bool(hit and hit.to_dict()["blocking_hit"])

    def smash(name, eye, aim, adjacent):
        yield from pose(eye, aim)
        if name == "House":
            ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
            yield from frames(32)
            yield from photo("Prompt")
            serial = kit.get_shot_serial()
            yield from input_action(pc, "FarmHeal")
            expect("H does not shoot", kit.get_shot_serial(), serial)
            expect("H leaves the window intact", windows.broken_count(), 0)
            yield from frames(20)
            ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
            expect("intact pane blocks Pawn", blocks_pawn(aim))
        yield from photo(name + "Intact")
        before = windows.broken_count()
        expect(name + " center", probe(aim))
        yield from attack(name)
        yield from photo(name + "Impact")
        expect(name + " one hit", windows.broken_count(), before + 1)
        expect(name + " gone", probe(aim), False)
        expect(name + " neighbor", probe(adjacent))
        if name == "House":
            expect("missing pane no longer blocks Pawn", blocks_pawn(aim), False)
            expect("neighbor still blocks Pawn", blocks_pawn(adjacent))
        yield from frames(75)
        yield from photo(name + "Broken")

    home = (-2929, 2803, 154.5)
    yield from smash("House", (-3170, 2775, 168), home, (-2929, 2864.33, 154.5))
    for label, center in [
        ("greenhouse", (-5890, -3111, 216.25)), ("gallery", (2818, -1276, 415.5)),
        ("command", (2950, 130, 2789)), ("east relay", (-1080, 3147.5, 736.5)),
        ("clinic", (-4453.5, 2490, 236.5)), ("lab", (-7255, 2882.5, 142.5)),
    ]:
        expect(label, probe(center))
    yield from pose((-6330, -3370, 185), (-5890, -3111, 216.25))
    yield from photo("Greenhouse")
    station = actors(world, unreal.AshFarmWarehouse)[0]
    shell = next(c for c in station.get_components_by_class(unreal.StaticMeshComponent)
                 if c.component_has_tag("Shell"))
    def station_point(x, y, z):
        p = unreal.MathLibrary.transform_location(shell.get_world_transform(), vec(x, y, z))
        return p.x, p.y, p.z

    shell_pane = station_point(-894, 294, 322.25)
    expect("warehouse", probe(shell_pane))
    yield from pose(station_point(1220, -395, 335), station_point(894, -290.5, 328))
    yield from photo("StationGlass")
    # Each legacy warehouse door or partition has an enclosing movement blocker.
    import struct
    stream = (root / "Content/0_/Glazing/Windows.bin").read_bytes()
    tags = ("Shell","Roof","PeopleDoor","DispatchWindows","SeedRoomEnvelope","SeedRoomDoor","SeedServiceDoor")
    parts = {t: next(c for c in station.get_components_by_class(unreal.StaticMeshComponent)
                     if c.component_has_tag(t)) for t in tags}
    for x,y,z,a,b,c,d,e,f,kind,n,m,style in struct.iter_unpack("<9f4B", stream[8:]):
        if kind < 16:
            continue
        tag = tags[kind-16]
        transform = parts[tag].get_world_transform()
        for i in range(n):
            u = (i+.5)/n-.5
            v = vec(x+u*a, y+u*b, z)
            normal = vec(0, 19, 0) if abs(a)>abs(b) else vec(19, 0, 0)
            start_pt, end_pt = [unreal.MathLibrary.transform_location(transform, p)
                                for p in (v-normal, v+normal)]
            # The gridded inspection light sits on the outside of a solid
            # door leaf. The inside ray must stop at the panel behind it.
            if tag == "PeopleDoor":
                expect("inspection light backing", windows.strike(start_pt, end_pt, pawn, True), False)
                start_pt, end_pt = end_pt, start_pt
            expect(f"{tag} {v}", windows.strike(start_pt, end_pt, pawn, True))
    city = (6992.2, -3066.65, 562)
    other = (6992.2, -2914.55, 562)
    # Beyond the old 100 m switch to flat windows, within laser range.
    yield from pose((-8310, -3090, 4200), city)
    expect("city glazing active at 157 m", probe(city))
    yield from smash("City", (6690, -3090, 541), city, other)
    expect("wall occludes", windows.strike(vec(6750, -2914.55, 0), vec(6994, -2914.55, 566), pawn, True), False)
    # From below the canopy, the intact neighbour is behind solid geometry.
    yield from pose((6830, -2914.55, 175), other)
    before = windows.broken_count()
    yield from attack("blocked shot")
    expect("cover stops projectile", windows.broken_count(), before)
    expect("covered neighbor remains", probe(other))
    yield from pose((6760, -3680, 164), (7016.9, -3722.5, 170))
    yield from photo("ShopGlass")
    expect("shop", probe((7016.9, -3722.5, 178.5)))
    yield from pose((6830, -3190, 182), (7010, -3325, 202))
    yield from photo("BrickDetail")
    yield from smash("Empire", (86791.4, -41326, 173.8), (87061.4, -41229, 186), (87061.4, -41344, 186))
    expect("distant sector released", probe(other), False)
    yield from pose((78143, 8942, 1100), (79683, 8744, 1090))
    yield from photo("CityGables")
    yield from pose((169753, -39776, 1400), (170869, -39984, 1170))
    yield from photo("CityDormers")
    yield from smash("Attic", (172563, -40527, 1160),
                     (172339.5, -40501.4, 1087.2), (172335.5, -40440.4, 1087.2))
    roof = (-71344, 19916, -9975.5)
    sky = (-71344, 20042, -9703)
    yield from pose(sky, roof)
    yield from photo("Clerestory")
    expect("clerestory", windows.strike(vec(*sky), vec(*roof) + vec(0, -5, -12), pawn, True))
    check("assign launcher to A", kit.assign_slot(0, unreal.FieldWeapon.LAUNCHER), True)
    yield from input_action(pc, "FarmGear1")
    yield from frames(30)
    yield from attack("inset skylight", "Rocket launcher")
    expect("rocket through outer roof skin", windows.broken_count(), 5)
    expect("skylight gone", windows.strike(vec(*sky), vec(*roof) + vec(0, -5, -12), pawn, True), False)
    yield from input_action(pc, "FarmReload")
    yield from until(lambda: not kit.is_reloading(), "reload launcher")
    expect("another rocket ready", kit.get_magazine(), 1)
    for name, eye, aim in [
        ("EndTower", (-87104.8,-3708.9,-7108.4), (-86806.4,-3740.4,-7108.4)),
        # First service bay at the current quarantine terrace. Centre of a
        # 52 cm light, offset from the vertical glazing bar by half a pane.
        ("ServiceBay", (-53786,7441,-8971), (-53786,7141,-8971)),
        ("Fanlight", (-76549.1,-8065.6,-9622.4), (-76587.2,-8363.2,-9622.4)),
    ]:
        yield from pose(eye, aim)
        yield from photo(name)
        expect(name, windows.strike(vec(*eye), vec(*aim)+(vec(*aim)-vec(*eye))*.056, pawn, True))
    yield from pose((6660, -3090, 471), city)
    expect("still gone on return", probe(city), False)
    expect("reloaded neighbor", probe(other))
    expect("farm damage persists", probe(home), False)
    expect("previews cause no damage", windows.broken_count(), 5)

    # A beam fired at the new eastern building must hit a single light.
    target, neighbor = (-1080, 3147.5, 736.5), (-1080, 3302.5, 736.5)
    check("assign laser to A", kit.assign_slot(0, unreal.FieldWeapon.LASER), True)
    yield from input_action(pc, "FarmGear1")
    yield from pose((-1430, 3147.5, 735), target)
    before = windows.broken_count()
    expect("east light ready", probe(target))
    yield from photo("RelayIntact")
    yield from attack("east relay", "Laser cannon")
    yield from photo("RelayImpact")
    expect("east laser breaks one pane", windows.broken_count(), before + 1)
    expect("east laser aperture", probe(target), False)
    expect("east neighboring pane", probe(neighbor))
    yield from frames(68)
    yield from photo("RelayBroken")
    yield from input_action(pc, "FarmGear2")
    yield from smash("Firehouse", (95066.12, -51038.86, 807.31),
                     (95321.12, -51038.86, 807.31), (95321.12, -50929.28, 807.31))
    yield from smash("Concourse", (91230.38, -56373.25, 292.42),
                     (91485.38, -56373.25, 292.42), (91485.38, -56480.04, 292.42))
    yield from smash("Terminal", (117291.81, 53360.55, 175.12),
                     (117546.81, 53360.55, 175.12), (117546.81, 53515.38, 175.12))
    yield from stop()
    check("all probes", failures, [])


exec(look[look.index("def tick(_dt):"):])
