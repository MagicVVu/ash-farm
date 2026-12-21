"""Run in a dedicated rendered UE editor with Main loaded."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/OnyxPIE"


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    world, pc, _, mode = yield from start()
    state = unreal.GameplayStatics.get_game_state(world)
    ui = pc.get_editor_property("terminal")
    mode.speed(1)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening",180)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    yield from input_action(pc, "FarmExploreView")
    yield from frames(32)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    state.set_editor_property("minute", 735)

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
        unreal.log("B02 PHOTO " + name)


    pump=actors(world,unreal.HandPump)[0].get_actor_location()
    check("pump off axis",abs(pump.y-2930)<10 and abs(pump.x-2500)<10,True)
    for name,eye,aim in [
        ("NorthDoor",(3980,0,2695),(4660,0,2650)),
        ("Landing",(4607,-410,770),(4607,640,1490)),
        ("Facade",(41,380,162),(2870,920,998)),
        ("Rampart",(-12740,0,164),(-9100,0,428)),
        ("Piston",(-10420,-203,155),(-9150,-803,477)),
        ("Front",(-8990,0,163),(4180,0,4820)),
        ("Gables",(-6820,1380,206),(-2240,3110,622)),
        ("Dragon",(-5620,0,5210),(4200,0,7000)),
        ("Profile",(-5560,-8670,3350),(4100,0,5260)),
        ("Face",(-830,-735,9340),(3090,-520,9670)),
        ("Onyx",(-1770,-2950,7850),(3530,-280,8860)),
        ("Crown",(-7200,1190,4950),(4100,0,6440)),
        ("PumpPlan",(2490,2650,1710),(2450,2700,0)),
        ("Plaza",(-1840,0,180),(3200,0,1910)),
        ("EasternPump",(2490,2370,209),(2500,2930,102)),
    ]:
        yield from view(eye,aim)
        yield from photo(name)
    state.set_editor_property("minute",1320)
    yield from view((-8920,0,646),(4180,0,4690))
    yield from frames(55)
    yield from photo("Vigil")
    yield from view((-11760,0,240),(-9100,0,630))
    yield from photo("Lock")
    state.set_editor_property("minute",405)
    report["routes"] = {}
    failed = []
    routes = {
        "Command": ((4607,-1500), [(1,1310),(0,4809),(1,0),(0,4130)]),
        "Forecourt": ((2700,-145), [(1,1910)]),
        "Archive": ((4607,-1500), [(1,-392),(0,3900)]),
        "Depot": ((650,-1160), [(0,1460)]),
        "Home": ((-3285,3070), [(0,-2375)]),
        "Bunk": ((-1275,3070), [(0,-365)]),
        "Clinic": ((-5365,3070), [(0,-4455)]),
        "Workshop": ((-2060,-3030), [(0,216)]),
        "Gallery": ((2430,-620), [(0,3340)]),
        "GateLane": ((-9840,0), [(0,-8700)]),
        "Tap": ((2490,2310), [(1,2800)]),
        "Water": ((2440,2570), [(0,4150)]),
        "GlassA": ((-6160,-2560), [(0,-5210)]),
        "GlassB": ((-6160,-3420), [(0,-5210)]),
        "Lab": ((-6900,2490), [(0,-7480)]),
    }
    # Start each run outside. All doorway and stair crossings use CharacterMovement.
    for name, (start_xy, path) in routes.items():
        movement.stop_movement_immediately()
        pawn.set_actor_location(unreal.Vector(*start_xy, 106), False, True)
        movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield from frames(10)
        points = report["routes"][name] = []
        back = [(0,4809),(1,1310),(0,4607),(1,-1500)] if name == "Command" else [(i,start_xy[i]) for i,_ in reversed(path)]
        for axis, goal in path + back:
            def pos():
                p = pawn.get_actor_location()
                return [round(p.x),round(p.y),round(p.z)]
            sign = 1 if goal > pos()[axis] else -1
            direction = unreal.Vector(sign if not axis else 0, sign if axis else 0, 0)
            prev = pos()[axis]
            for frame in range(800):
                here = pos()[axis]
                if sign*(goal-here) < 12:
                    break
                if frame and frame % 32 == 0:
                    if abs(prev-here) < 4:
                        break
                    prev = here
                pawn.add_movement_input(direction, 1, True)
                yield
            movement.stop_movement_immediately()
            yield from frames(6)
            points.append(pos())
            if abs(pos()[axis]-goal) > 40 or pos()[2] < 50:
                failed.append(name)
                break
        if name=="Command" and (len(points)<4 or points[3][2]<2600):
            failed.append(name)
        if name in ("Command","Archive") and (points[0][2] < (1600 if name == "Command" else 680) or points[-1][2] > 140):
            failed.append(name)
        unreal.log("B02 " + name + str(points))
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    check("original fields", len(beds), 6)
    for i, bed in enumerate(beds):
        if not bed.get_editor_property("current_plant"):
            row = ["Carrot", "Cabbage", "Corn", "Beet", "Cabbage", "Potato"][i]
            stock.add_resource("Seed_"+row, 1)
            check("plant "+row, bed.plant_seed(row), True)
        bed.apply_water(80)
        bed.set_editor_property("debug_growth_seconds", 10000)
        bed.debug_advance_growth()
        check("maturity "+str(i), bed.get_editor_property("current_plant").is_mature(), True)
        rows = bed.get_component_by_class(unreal.InstancedStaticMeshComponent)
        check("rows "+str(i), rows.get_instance_count() in (255, 300), True)
    state.set_editor_property("minute", 965)
    yield from frames(46)
    for name, eye, aim in [
        ("Tactical",(4080,0,2748),(3500,0,2603)),
        ("Console",(3500,0,2698),(3100,0,2641)),
        ("Portal",(1670,-510,167),(2800,-620,245)),
        ("Beds",(-2010,279,143),(-1670,697,94)),
        ("Overlook",(3875,0,2920),(3210,0,2610)),
        ("Relief",(3990,60,2800),(3750,0,2623)),
        ("LabDesk",(-7440,2690,190),(-7650,2770,130)),
        ("Tower",(-2160,0,206),(3500,0,1565)),
        ("Gate",(-11750,0,217),(-8850,0,655)),
        ("Habitat",(-3930,2220,186),(-2210,3070,235)),
        ("Nursery",(-5680,-3420,176),(-3240,-3420,185)),
        ("Approach",(-8400,-350,2520),(-1910,0,270)),
        ("Mill",(-1170,-90,185),(3500,0,1425)),
        ("Lift",(-1560,-2720,192),(-814,-3390,163)),
        ("Desk",(-2201,-2720,173),(-1810,-3020,235)),
        ("Depot",(1020,-1160,184),(1680,-1510,143)),
        ("Archive",(4040,-392,774),(3230,-392,741)),
        ("Radio",(3690,470,2695),(3090,470,2638)),
        ("Clock",(2905,-620,153),(3640,-620,286)),
        ("Home",(-2850,3070,159),(-2070,3070,161)),
        ("Bunk",(-760,3070,165),(-125,3070,132)),
        ("Clinic",(-4850,3070,164),(-4220,3070,133)),
        ("Workshop",(-1680,-3000,165),(-697,-3230,170)),
        ("Command",(4270,1100,2710),(3390,0,2660)),
        ("Gallery",(2940,-948,182),(3740,-565,148)),
        ("Water",(3100,2570,171),(3990,2570,160)),
        ("Lab",(-7320,2526,173),(-7800,2840,130)),
        ("Base",(-13200,-380,6040),(-2120,0,254)),
    ]:
        yield from view(eye, aim)
        if name=="Desk":
            yield from frames(60)
        yield from photo(name)
    state.set_editor_property("minute", 1320)
    yield from view((-13200, -380, 6040), (-2120, 0, 254))
    yield from frames(45)
    yield from photo("Night")
    check("harvest", beds[0].harvest_to_warehouse(), True)
    check("cleared field", beds[0].get_component_by_class(unreal.InstancedStaticMeshComponent).get_instance_count(), 0)
    check("walk in and return", failed, [])
    yield from stop()


exec(look[look.index("def tick(_dt):"):])
