"""Run in a dedicated rendered UE editor with Main loaded."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
look = (root / "Tools/M04/Warehouse/verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/KeepPIE"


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
    movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
    pawn.set_actor_location(unreal.Vector(3210,-620,106),False,True)
    yield from frames(12)
    for dest, height in (("command",2520),("lobby",6)):
        yield from input_action(pc,"FarmInteract")
        yield from frames(15)
        pos_lift=pawn.get_actor_location()
        unreal.log("KEEP "+dest+str(pos_lift))
        check("lift "+dest,abs(pos_lift.z-height-96)<26,True)
    for n,count in ((-450,5),(-2460,3),(-4540,4),(-6160,3)):
        pawn.set_actor_location(unreal.Vector(-6520,3410,105) if n==-6160 else unreal.Vector(n-280,3070,105),False,True)
        yield from frames(12)
        for deck in [*range(1,count),0]:
            yield from input_action(pc,"FarmInteract")
            yield from frames(6)
            ui.command("TestClick_Deck"+str(deck))
            yield from frames(10)
            pos=pawn.get_actor_location()
            unreal.log("KEEP EAST "+str(pos))
            check("floor %d / %d"%(n,deck),abs(pos.z-(102+500*deck+(100 if deck and n==-2460 else 0)))<30,True)
    beast,=unreal.GameplayStatics.get_all_actors_with_tag(world,"GreylineVesper")
    body=next(c for c in beast.get_components_by_class(unreal.StaticMeshComponent) if c.static_mesh.get_name()=="SM_Vesper")
    bubbles=beast.get_component_by_class(unreal.InstancedStaticMeshComponent)
    check("bubbles",bubbles.get_instance_count(),144)
    sample=bubbles.get_instance_transform(8,False).translation
    before=body.get_world_location()
    yield from frames(27)
    check("bubbles rise",sample!=bubbles.get_instance_transform(8,False).translation,True)
    check("stasis motion",before!=body.get_world_location(),True)
    kit=pc.get_expedition_loadout()
    kits=kit.get_medkits()
    pawn.set_actor_location(unreal.Vector(-4550,3070,105),False,True)
    yield from frames(12)
    kit.take_hit(35,None)
    check("injured",kit.get_health()<100,True)
    yield from input_action(pc,"FarmInteract")
    yield from frames(10)
    ui.command("TestClick_Talk")
    yield from frames(6)
    yield from photo("Chat",True)
    ui.command("TestClick_Treat")
    yield from frames(5)
    check("treated",kit.get_health(),100)
    ui.command("TestClick_Treat")
    yield from frames(5)
    check("full health",kit.get_health(),100)
    yield from photo("Treated",True)
    check("no cost",kit.get_medkits(),kits)
    ui.command("Close")
    yield from frames(10)

    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    for name,eye,aim in [
        ("Research",(-5300,95,1070),(-5600,3100,784)),
        ("Portal05",(-6200,1640,167),(-6160,2620,320)),
        ("Lobby05",(-6260,2460,164),(-6110,3050,247)),
        ("Tank",(-6160,2470,746),(-6160,3070,816)),
        ("Vesper",(-6090,2560,1126),(-6133,3070,1090)),
        ("Analysis",(-5660,2920,684),(-6000,3530,677)),
        ("Deck",(-5690,2600,1210),(-5990,3080,1120)),
        ("Skybridge",(-5006,2770,663),(-5940,2770,663)),
        ("Joy",(-4520,3070,151),(-4390,3070,144)),
        ("Ward",(-4620,3020,675),(-4330,3450,620)),
        ("Signal",(-584,3070,2170),(-180,3070,2160)),
        ("EastSky",(-4890,-1680,1530),(-2330,3070,1250)),
        ("Lobby",(2850,-620,165),(3250,-620,164)),
        ("Command",(3920,333,2689),(4180,0,2695)),
        ("Facade",(41,380,162),(2870,920,998)),
        ("Rampart",(-11600,-525,196),(-9100,0,1066)),
        ("East",(-3020,300,907),(-2530,3070,712)),
        ("West",(-3180,-760,623),(-1270,-3050,717)),
        ("Crops",(-7600,0,3020),(-3770,0,0)),
        ("Clinic",(-4850,3070,164),(-4220,3070,133)),
        ("Bunk",(-760,3070,165),(-125,3070,132)),
        ("Home",(-2850,3070,159),(-2070,3070,161)),
    ]:
        yield from view(eye,aim)
        yield from photo(name)
    state.set_editor_property("minute",1255)
    yield from view((-5300,95,1070),(-5600,3100,784))
    yield from frames(65)
    yield from photo("Night05")
    state.set_editor_property("minute",405)
    report["routes"] = {}
    failed = []
    routes = {
        "Research": ((-6160,2030),[(1,2760)]),
        "Skybridge": ((-4820,3070),[(1,2770),(0,-5800),(1,3380),(0,-6520)]),
        "Forecourt": ((2700,-145), [(1,1910)]),
        "Depot": ((650,-1160), [(0,1460)]),
        "Home": ((-3285,3070), [(0,-2375)]),
        "Bunk": ((-1275,3070), [(0,-462)]),
        "Clinic": ((-5365,3070), [(0,-4550)]),
        "Workshop": ((-2060,-3030), [(0,216)]),
        "Gallery": ((2430,-620), [(0,3340)]),
        "GateLane": ((-9840,0), [(0,-8700)]),
        "Tap": ((2490,2310), [(1,2800)]),
        "Water": ((2440,2570), [(0,4150)]),
        "GlassA": ((-6160,-2560), [(0,-5210)]),
        "GlassB": ((-6160,-3420), [(0,-5210)]),
        "Lab": ((-6900,2490), [(0,-7480)]),
    }
    # Walk through each door in both directions using CharacterMovement.
    for name, (start_xy, path) in routes.items():
        movement.stop_movement_immediately()
        pawn.set_actor_location(unreal.Vector(*start_xy, 606 if name=="Skybridge" else 106), False, True)
        movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield from frames(10)
        points = report["routes"][name] = []
        back=[]
        waypoint=list(start_xy)
        for axis,goal in path:
            back.insert(0,(axis,waypoint[axis]))
            waypoint[axis]=goal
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
            if abs(pos()[axis]-goal) > 40 or pos()[2] < (560 if name=="Skybridge" else 50):
                failed.append(name)
                break
        unreal.log("B02 " + name + str(points))
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    check("original fields", len(beds), 6)
    for i, bed in enumerate(beds):
        check("initial field "+str(i),bool(bed.get_editor_property("current_plant")),True)
        bed.set_editor_property("debug_growth_seconds", 10000)
        for _ in range(2 - bed.get_waterings()):
            check("bottle for field "+str(i), bed.water_from_pack(), True)
            bed.debug_advance_growth()
        check("maturity "+str(i), bed.get_editor_property("current_plant").is_mature(), True)
        rows = bed.get_component_by_class(unreal.InstancedStaticMeshComponent)
        check("rows "+str(i), rows.get_instance_count() in (255, 300), True)
    for i,bed in enumerate(beds):
        check("harvest "+str(i),bed.harvest_to_warehouse(),True)
        check("cleared "+str(i),bed.get_component_by_class(unreal.InstancedStaticMeshComponent).get_instance_count(),0)
        stock.add_resource("Seed_Carrot",1)
        check("replant "+str(i),bed.plant_seed("Carrot"),True)
    check("walk in and return", failed, [])
    yield from stop()


exec(look[look.index("def tick(_dt):"):])
