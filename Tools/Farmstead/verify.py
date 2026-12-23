"""Run in a dedicated rendered UE editor with Main loaded."""
from pathlib import Path
import os
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/Farmstead"


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    world, pc, _, mode = yield from start()
    state = unreal.GameplayStatics.get_game_state(world)
    ui = pc.get_editor_property("terminal")
    mode.speed(1)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening")
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    yield from input_action(pc, "FarmExploreView")
    yield from frames(32)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    pawn.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    state.set_editor_property("minute", 695)
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    check("original fields", len(beds), 6)
    for bed in beds:
        unreal.log("PARCEL "+str(bed.get_actor_location()))
    unreal.log("NAV "+str(actors(world,unreal.NavMeshBoundsVolume)[0].get_actor_bounds(False)))
    def view(eye, aim):
        p = unreal.Vector(*eye)
        pawn.set_actor_location(p-unreal.Vector(0, 0, 68), False, True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(p, unreal.Vector(*aim)), False, True)
        yield from frames(23)

    def photo(name, hud=False):
        if not hud:
            ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
        yield from frames(13)
        ui.command("Capture")
        (root / "Saved/Greyline.png").replace(output / (name+".png"))
        ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        report["screenshots"].append(name)
        unreal.log("SEEDLAB " + name)

    yield from view((-9900, -70, 4940), (-1950, 0, 500))
    yield from photo("Opening")
    # Demonstration planting in this test session only.
    for i, bed in enumerate(beds):
        if not bed.get_editor_property("current_plant"):
            row = ["Carrot", "Cabbage", "Corn", "Beet", "Cabbage", "Potato"][i]
            stock.add_resource("Seed_"+row, 1)
            check("plant "+row, bed.plant_seed(row), True)
        bed.set_editor_property("debug_growth_seconds", 10000)
        for _ in range(2 - bed.get_waterings()):
            check("bottle for field "+str(i), bed.water_from_pack(), True)
            bed.debug_advance_growth()
        check("maturity "+str(i), bed.get_editor_property("current_plant").is_mature(), True)
        rows = bed.get_component_by_class(unreal.InstancedStaticMeshComponent)
        check("rows "+str(i), rows.get_instance_count() in (255, 300), True)
    well, = actors(world,unreal.HandPump)
    at = well.get_actor_location()
    for name, eye, aim in [
        ("Plan", (-3000, 0, 18100), (-2900, 0, 0)),
        ("Mill", (-650, -90, 460), (3500, 0, 950)),
        ("Lane", (-6400, -2060, 178), (-2110, -1970, 237)),
        ("Gate", (-9510, 0, 154), (-3500, 0, 270)),
        ("Nursery", (-6080, -2600, 142), (-3600, -2600, 147)),
        ("View", (-13200, -380, 6040), (-2120, 0, 254)),
        ("Pump", (at.x-10, at.y-560, at.z+209), (at.x, at.y, at.z+102)),
        ("Yard", (2470, 76, 1190), (526, -260, 0)),
        ("Porch", (-1880, 2100, 143), (-943, 2950, 89)),
        ("Dock", (-166, -2490, 155), (880, -2190, 75)),
        ("Court", (2500, 240, 250), (1150, 0, 147))]:
        yield from view(eye,aim)
        yield from photo(name)
    if os.environ.get("ASHFARM_FACADES")=="1":
        import runpy
        views = runpy.run_path(str(root / "Tools/Farmstead/facade_views.py"))["VIEWS"]
        for name, (eye, aim) in views.items():
            yield from view(eye,aim)
            yield from photo(name)
    state.set_editor_property("minute", 1320)
    yield from view((-13200, -380, 6040), (-2120, 0, 254))
    yield from frames(45)
    yield from photo("Night")
    check("harvest", beds[0].harvest_to_warehouse(), True)
    check("cleared field", beds[0].get_component_by_class(unreal.InstancedStaticMeshComponent).get_instance_count(), 0)
    yield from stop()


exec(look[look.index("def tick(_dt):"):])
