"""UE Python, Main stopped. Exercise actual enhanced input, collisions, rewards and season restart."""
import os
from pathlib import Path
import shutil
import sys
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root/"Tools/M07/verify_main.py").read_text(encoding="utf-8-sig").split("def exercise():")[0])
output = Path(os.environ.get("ASHFARM_CALDERA_OUTPUT", root/"Saved/Caldera"))
output.mkdir(exist_ok=True, parents=True)
report["screenshots"] = []
stations=json.loads((root/"ArtSource/Caldera/Territories/layout.json").read_text(encoding="utf-8"))["stations"]
terrain=json.loads((root/"ArtSource/Caldera/Landforms/landforms.json").read_text(encoding="utf-8"))

# Only the main sanctum moved. All survey, station and patrol positions
# remain in basin-local east, north, elevation centimetres.
SANCTUM = (-12600,15000,1180)


def sanctum(e,n,z):
    return e+SANCTUM[0],n+SANCTUM[1],z+SANCTUM[2]


def xyz(e, n, z):
    return unreal.Vector(-73000+n, 21000+e, -10500+z)


def hall_xyz(e,n,z):
    return xyz(*sanctum(e,n,z))


def clearance(world):
    # The static editor world lacks the district. Sweep the original expedition routes during play.
    sys.path.insert(0,str(root/"Tools/M04/Warehouse"))
    sys.path.insert(0,str(root/"Tools/Caldera"))
    try:
        import verify_expedition as survey
        import ny_plan
        import courts
    finally:
        del sys.path[:2]
    routes, nominal = survey.routes()
    paths = {name:routes[name] for name in ("BasinNorth","BasinSouth","BasinWest","WestRoad",
             "RefractionGate","Crater","Ark","Starport","Highway","Windfarm","Cooling","EastPass",
             "NY_Approach","NY_Entrance","WestPass","Reactor","Pylon","WaterTower","GrainLift")}
    # Check both directions through the grain ramps and Route 04 cabins with
    # the runtime district present. Use their deck heights, not the valley floor.
    rooms = {name:routes[name] for name in ("GrainBin01","GrainBin02","GrainBin03","GrainLiftRoom")}
    cabins = {name:path for name,path in survey.doorways().items() if name.endswith(" quarantine")}
    if len(cabins)<2:
        raise AssertionError("Missing Route 04 quarantine entrances")
    rooms.update(cabins)
    paths.update({name:path+path[-2::-1] for name,path in rooms.items()})
    for name, coords in {
            "WestArcade":[(-22300,1200),(-24400,1200)],
            "BasinEast":[(0,0),(3190,0)],
            "RegentWestEast":[(-1871,291),(2529,291)],
            "RegentSouthNorth":[(329,-1909),(329,2491)],
            "Dome":[(9100,14300),(9100,20800)],
            "Spire":[(-14500,-15600),(-14500,-8300)],
            "LensCircuit":[(9100,16810),(8435,17416),(9765,17416),(9100,18568),(8435,17416)],
            "ForgeCircuit":[(-14500,-11665),(-13680,-12500),(-14500,-13320),(-15320,-12500),(-14500,-11665)],
            "CheckpointNest":[(-16200,14900),(-15640,16000)],
            "DomeNest":[(7200,7500),(7500,7660)],
            "SpireNest":[(-13400,-8500),(-13700,-8660)],
            "EastArcade":[(21800,-6600),(23100,-6600),(23400,-6300),(23720,-6300),(23800,-6100),(24000,-6100)]}.items():
        paths[name]=[ny_plan.basin_world(e,n,0) for e,n in coords]
    hall_paths = {
        "TideToAltar":[(-1280,1290),(-240,1290),(-195,606)],
        "FluxToAltar":[(1280,1290),(-240,1290),(-195,606)],
        "CounterCircuit":[(-195,606),(610,-260),(-610,-260),(-195,606)]}
    for name,coords in hall_paths.items():
        paths[name]=[ny_plan.basin_world(*sanctum(e,n,0)) for e,n in coords]
    for i,site in enumerate(stations):
        e,n,z=site["desk"]
        end=site["toe"]
        sign=1 if end[1]>n else -1
        paths["Station"+str(i)]=[ny_plan.basin_world(*v) for v in
            (end,(e,n+sign*457,z),site["player"])]
    for key,walks in terrain["walks"].items():
        for i,walk in enumerate(walks):
            paths[key+"_"+str(i)]=[ny_plan.basin_world(*v) for v in walk]
    def floor(name,x,y,z):
        if name in hall_paths or name in rooms or name.startswith("Station") or name.split("_")[0] in terrain["walks"]:
            return z
        base = nominal(name if name in routes else "BasinNorth",x,y,z)
        if name in ("Dome","Spire","LensCircuit","ForgeCircuit"):
            return max(base,courts.axis_height(int(name in ("Spire","ForgeCircuit")),y+73000)-10500)
        return base
    report["routes"] = {name:survey.walk(world,name,path,floor) for name,path in paths.items()}
    for name,result in report["routes"].items():
        if not result["passed"]:
            unreal.log_warning("CALDERA_BLOCKED "+name+" "+str(result["issues"][:2]))


def exercise():
    check("map", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, _, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    basin, = actors(world, unreal.EclipseBasin)
    check("cold", basin.get_pollution(), 100)
    check("no idle guardian", len(actors(world,unreal.EclipseWarden)), 0)
    unreal.SystemLibrary.execute_console_command(world, "FarmBasin", pc)
    yield from frames(8)
    check("preview G", pc.is_first_person(), True)
    check("preview portal", (pawn.get_actor_location()-xyz(1200,12650,640)).length()<100, True)
    meshes = [c.get_editor_property("static_mesh") for c in basin.get_components_by_class(unreal.StaticMeshComponent)]
    check("all Caldera parts present",all(meshes),True)
    check("distinct architecture and effects",len({m.get_name() for m in meshes}),45)
    parts = {c.get_editor_property("static_mesh").get_name(): c
             for c in basin.get_components_by_class(unreal.StaticMeshComponent)}
    for key in ("SM_AstralRegent","SM_CalderaRing"):
        check("ring landmark "+key,key in parts,True)
    for key in ("MasonryNave","MasonryRelays","MasonryCourts","RimFootings","RimHyphae","TerritoryTrails","LensDust","SiltWind","ForgeEmbers"):
        item=parts["SM_"+key]
        check("detail collision "+key,item.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION,True)
    for key in ("EclipseHall","SluiceDoor","Valve","CourtLens","CourtForge","RimWest","RimHyphae","AstralRegent","CalderaRing",
                "TerritorySanctum","TerritoryLens","TerritoryForge"):
        comp=parts["SM_"+key]
        check("relic surface "+key,any(comp.get_material(k).get_name().startswith("MI_Relic_")
                  for k in range(comp.get_num_materials())),True)
    flock, = actors(world,unreal.EclipseFlock)
    batches = flock.get_components_by_class(unreal.InstancedStaticMeshComponent)
    check("migration batches",len(batches),4)
    relic=unreal.load_asset("/Game/0_/Warehouse/Greyline/Caldera/M_Relic")
    check("instanced skin supported",relic.get_editor_property("used_with_instanced_static_meshes"),True)

    def world_pose(at, target):
        movement.stop_movement_immediately()
        pawn.set_actor_location(at-unreal.Vector(0,0,68),False,True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(at,target),False,True)

    def pose(eye, target):
        world_pose(xyz(*eye),xyz(*target))

    def hall_pose(eye, target):
        world_pose(hall_xyz(*eye),hall_xyz(*target))

    def use():
        yield from input_action(pc,"FarmInteract")

    def seconds(dt):
        end = unreal.GameplayStatics.get_time_seconds(world)+dt
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world)>=end,"motion "+str(dt),12)

    def phase(name, seconds=14):
        # Cold asset streaming can stall a rendered frame. Encounter timers run in the world.
        end = unreal.GameplayStatics.get_time_seconds(world) + seconds
        deadline = time.monotonic() + 55
        while basin.get_phase() != getattr(unreal.EclipsePhase,name):
            if time.monotonic()>deadline or unreal.GameplayStatics.get_time_seconds(world)>end:
                raise TimeoutError(f"{name} from {basin.get_phase()} at {pawn.get_actor_location()} page {ui.get_page()}")
            yield
        unreal.log(f"CALDERA_PHASE {name} seals={basin.get_seals()} integrity={basin.get_integrity()}")

    def shot(name, hud=False, wait=18):
        # TickFieldView stows the first-person hands while the terminal is
        # collapsed. Give it a complete frame before requesting a raw shot.
        ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE if hud else unreal.SlateVisibility.COLLAPSED)
        yield from frames(max(wait,2))
        target = output/(name+".png")
        if hud:
            src = root/"Saved/Greyline.png"
            stamp = src.stat().st_mtime_ns if src.exists() else 0
            ui.command("Capture")
            yield from until(lambda: src.exists() and src.stat().st_mtime_ns!=stamp,"capture",12)
            shutil.copyfile(src,target)
        else:
            prefix = "raw-"+str(time.time_ns())
            unreal.SystemLibrary.execute_console_command(world, f'shot filename="{(output/prefix).as_posix()}.png"',pc)
            yield from until(lambda:any(p.stat().st_size>0 for p in output.glob(prefix+"*.png")),"shot",15)
            next(output.glob(prefix+"*.png")).replace(target)
            ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        report["screenshots"].append(name+".png")
        unreal.log("CALDERA_SHOT "+name)

    def advance(minute):
        state.set_editor_property("minute", minute)
        yield from until(lambda:state.get_editor_property("minute")>minute,"lighting")

    def door_open(e):
        hit = unreal.SystemLibrary.line_trace_single_by_profile(world,hall_xyz(e,1300,120),hall_xyz(e,1690,120),
                  "Pawn",False,[pawn],unreal.DrawDebugTrace.NONE,False)
        return not hit or not hit.to_dict()["blocking_hit"]

    def walk(direction, destination):
        subsystem, = [s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                      if isinstance(s.get_outer(),unreal.LocalPlayer)]
        action = unreal.find_object(pc,"FarmPanForward" if direction==1 else "FarmPanBackward")
        deadline = time.monotonic()+7
        target_x=hall_xyz(0,destination,0).x
        while (pawn.get_actor_location().x-target_x)*direction<0:
            if time.monotonic()>deadline:
                raise AssertionError("threshold blocked at "+str(pawn.get_actor_location()))
            subsystem.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
            yield
        movement.stop_movement_immediately()
        yield from frames(4)

    yield from shot("Approach",True)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    pose((0,5100,1150),(-1330,5600,1630))
    yield from until(lambda:batches[0].get_instance_count()>=2,"mixed ages",24)
    check("migration limit",max(b.get_instance_count() for b in batches)<=8,True)
    check("flight assets",all(b.get_editor_property("static_mesh") for b in batches),True)
    lead=batches[0].get_instance_transform(0,True).get_editor_property("translation")
    target=(lead.y-21000,lead.x+73000,lead.z+10500)
    pose((target[0]-1360,target[1]-670,target[2]-134),target)
    yield from shot("Migration",False,8)
    for name,eye,target in [
        ("Corona",(-6480,13100,4680),(0,0,5600)),
        ("North",(1100,13400,930),(0,0,5260)),
        ("West",(-17400,2000,3400),(-23300,1200,3600)),
        ("East",(13700,-9300,2700),(22800,-6600,3100)),
        ("South",(4400,-10700,10200),(8300,-26600,8800)),
        ("Dome",(3300,4900,4200),(9100,17800,5200)),
        ("Crescent",(-8100,2400,13900),(-25600,2300,2100)),
        ("Waterway",(22300,3190,6350),(27330,3490,3500)),
        ("WestRoots",(-21920,1160,1975),(-22520,1675,2170)),
        ("FurnaceRamp",(-14495,-10590,1750),(-14500,-12500,2540)),
        ("ThreeCourts",(-24300,23300,19500),(0,0,2900)),
        ("Panorama",(25700,-27300,16500),(0,0,4900)),
        ("Spire",(-2400,2300,4700),(-14500,-12500,8000)),
        ("Source",(400,4450,3530),(0,0,820)),
        ("Bridge",(-16200,18200,1470),(-16200,24200,4320)),
        ("Brooklyn",(-16200,35850,8580),(-16200,52100,12600)),
        ("Fingers",(-16200,49300,10690),(-15700,51000,10612)),
        ("Invasion",(-8300,10400,7000),(-1100,-1250,0))]:
        if name in ("Corona","North","Source"):
            hall_pose(eye,target)
        else:
            pose(eye,target)
        yield from shot(name)
    for i in (1,2,3,12):
        movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        unreal.SystemLibrary.execute_console_command(world,"FarmTide "+str(i),pc)
        yield from frames(10)
        yield from until(lambda:movement.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_WALKING,"landing "+str(i),6)
        check("ground stop "+str(i),movement.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_WALKING,True)
        yield from shot("Stop"+str(i),True,8)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    yield from advance(685)
    hall_pose((-5250,11920,3800),(0,0,5400))
    yield from shot("Day")
    for name,eye,target in [
            ("Regent",(2360,15300,5250),(329,291,7030)),
            ("RegentDay",(-1690,15410,3850),(329,291,6960)),
            ("RegentFace",(2500,10060,9740),(329,291,9020)),
            ("Avenues",(330,-5300,21800),(329,291,1200)),
            ("Medallion",(7570,-3000,1640),(6170,-4610,160)),
            ("RingPass",(7870,1430,410),(7110,4340,280)),
            ("RegentCourt",(1380,5780,290),(329,291,2010)),
            ("RegentCrown",(-3810,8750,10380),(329,291,9180)),
            ("RegentArch",(400,2700,198),(329,291,469)),
            ("RegentRoad",(-4650,23200,3160),(329,291,6640)),
            ("RingPlan",(329,-5620,56600),(329,291,2050)),
            ("CourtsMap",(-31900,27000,33200),(0,800,1950)),
            ("EastWalk",(11200,0,3170),(2200,0,390)),
            ("LensApproach",(9100,9540,4080),(9100,17800,2380)),
            ("ForgeApproach",(-14500,-3610,4930),(-14500,-12500,1870)),
            ("Procession",(7250,-1340,427),(7100,1500,294))]:
        pose(eye,target)
        yield from shot(name)
    if os.environ.get("ASHFARM_FACADES")=="1":
        import runpy
        views = runpy.run_path(str(root / "Tools/Caldera/facade_views.py"))["VIEWS"]
        for name, (eye, aim) in views.items():
            pose(eye,aim)
            yield from shot(name)
    for name,view in terrain["views"].items():
        pose(view["eye"],view["focus"])
        yield from shot(name)
    for i,site in enumerate(stations):
        e,n,z=site["desk"]
        d=-1 if site["toe"][1]<n else 1
        pose((e-d*1160,n+d*2510,z+990),(e,n,z+768))
        yield from shot("Outpost"+str(i))
    for name,eye,target in [
            ("SanctumApproach",(5900,14600,3210),(0,0,5780)),
            ("SanctumCrown",(-5100,7340,10420),(-910,340,8440)),
            ("SanctumGate",(490,4820,325),(0,580,1720))]:
        hall_pose(eye,target)
        yield from shot(name)
    hall_pose((-1830,2940,266),(-1270,1850,378))
    yield from shot("Roofline")
    hall_pose((380,3420,356),(0,0,2500))
    yield from shot("Pilgrim")
    pose((-15640,19210,10310),(0,-510,3190))
    yield from shot("Drainage")
    clearance(world)
    movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
    # Visit each sector before suppression. Sentries must move, respond to a confirmed
    # hit, and be recalled without reactivating a neighbouring branch.
    for i,site in enumerate(stations):
        unreal.SystemLibrary.execute_console_command(world,"FarmTide "+str(6+i),pc)
        yield from frames(14)
        yield from until(lambda:movement.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_WALKING,"outpost "+str(i),8)
        check("ground "+str(i),(pawn.get_actor_location()-xyz(*site["player"])).length()<120,True)
        check("initial station "+str(i),basin.is_station_active(i),False)
        if i%2==0:
            yield from until(lambda:basin.get_watch_count()>0,"nearby patrol",12)
            moving=[g for g in actors(world,unreal.EclipseSentry) if not g.get_editor_property("hidden")]
            check("patrol cap "+str(i),len(moving)<=6,True)
            hero=min(moving,key=lambda g:(pawn.get_actor_location()-g.get_actor_location()).length())
            at=hero.get_actor_location()
            yield from seconds(.28)
            check("guard motion "+str(i),(hero.get_actor_location()-at).length()>12,True)
            aim=hero.get_actor_location()
            dest=(aim.y-21000,aim.x+73000,aim.z+10500)
            movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
            forward=hero.get_actor_forward_vector()
            pose((dest[0]+351*forward.y-157*forward.x,dest[1]+351*forward.x+157*forward.y,dest[2]+90),dest)
            blur=unreal.SystemLibrary.get_console_variable_int_value("r.MotionBlurQuality")
            unreal.SystemLibrary.execute_console_command(world,"r.MotionBlurQuality 0",pc)
            yield from shot("Guard"+str(i//2),False,5)
            unreal.SystemLibrary.execute_console_command(world,"r.MotionBlurQuality "+str(blur),pc)
            previous=basin.get_repelled()
            if i==0:
                # The southern loop crosses the 25 m sanctuary. Stand just beyond its
                # edge, within the 12.5 m sight radius even at its innermost point.
                # Earlier camera moves can also have started a six-second cooldown.
                deadline=unreal.GameplayStatics.get_time_seconds(world)+10
                while unreal.GameplayStatics.get_time_seconds(world)<deadline:
                    if basin.get_threat_route()>=0:break
                    centre=hero.get_actor_location()
                    offset=centre-xyz(0,0,0)
                    distance=math.hypot(offset.x,offset.y)
                    side=max(0.,2570.-distance)
                    pawn.set_actor_location(centre+unreal.Vector(side*offset.x/distance,side*offset.y/distance,-182),False,True)
                    yield
                check("patrol lock",basin.get_threat_route()>=0,True)
            if basin.get_threat_route()>=0:
                yield from use()
            else:
                check("ranged repel "+str(i),basin.try_weapon_hit(hero,pawn),True)
            check("repelled "+str(i),basin.get_repelled(),previous+1)
            movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
            unreal.SystemLibrary.execute_console_command(world,"FarmTide "+str(6+i),pc)
            yield from frames(14)
        yield from use()
        yield from frames(9)
        check("powered station "+str(i),basin.is_station_active(i),True)
        yield from shot("Desk"+str(i),True,5)
        yield from use()
        check("repeat station "+str(i),basin.is_station_active(i),i%2==0)
        if i%2:
            yield from use()
            check("recall "+str(i),basin.is_station_active(i),True)
    yield from frames(12)
    check("safe territories",basin.get_watch_count(),0)
    check("power still gated",basin.get_relays(),0)
    for i,(e,n,z,de,dn,branch) in enumerate([(-15300,16000,1180,-340,0,"North"),
                (7500,8000,212,0,-340,"East"),(-13700,-9000,95,0,340,"South")]):
        overlay = parts["SM_Blight"+branch]
        check("active "+branch,overlay.is_visible(),True)
        if i==0:
            pose((e-712,n-170,z+210),(e,n,z+167))
            yield from shot("Nest",True)
        pose((e+de,n+dn,z+192),(e,n,z+168))
        yield from frames(10)
        yield from use()
        yield from frames(8)
        check("isolate "+branch,basin.get_isolated_nests(),i+1)
        check("dormant "+branch,overlay.is_visible(),False)
        yield from use()
        check("no second isolation "+branch,basin.get_isolated_nests(),i+1)
        if i==0:
            pose((e-712,n-170,z+210),(e,n,z+167))
            yield from seconds(1.65)
            yield from shot("Husk",True,6)
    check("branch reduction",basin.get_pollution(),64)
    for i,(e,n,z,sign) in enumerate([(-21900,1200,1686,1),(21400,-6600,464,-1)]):
        pose((e+sign*194,n,z+205),(e,n,z+123))
        yield from frames(6)
        yield from use()
        check("archive "+str(i+1),basin.get_records(),i+1)
        yield from shot("Log"+str(i+1),True)
    hall_pose((-170,590,190),(-375,590,113))
    yield from frames(6)
    yield from use()
    check("altar gated",len(actors(world,unreal.EclipseWarden)),0)
    yield from shot("Nave",True)
    for i,e in enumerate([-1280,1280]):
        hall_pose((e,1305,182),(e,1600,136))
        yield from frames(8)
        yield from shot("Closed"+str(i),True)
        check("solid "+str(i),door_open(e),False)
        kit=pc.get_expedition_loadout()
        serial=kit.get_shot_serial()
        yield from input_action(pc, "FarmContext")
        yield from seconds(.45)
        check("RMB leaves gate shut "+str(i),door_open(e),False)
        yield from input_action(pc, "FarmSelect" if i==0 else "FarmInteract")
        check("gate interaction does not shoot "+str(i),kit.get_shot_serial(),serial)
        yield from seconds(1.52)
        check("open "+str(i),door_open(e),True)
        yield from walk(1,1522)
        yield from use()
        yield from seconds(.4)
        check("safety "+str(i),door_open(e),True)
        yield from walk(1,1780)
        hall_pose((e,1792,187),(e,2040,152))
        yield from frames(5)
        yield from use()
        check("power "+str(i),basin.get_relays(),i+1)
        yield from shot("Room"+str(i),True)
        yield from walk(-1,1350)
        yield from use()
        yield from seconds(1.5)
        check("closed again "+str(i),door_open(e),False)
    check("cooling",basin.get_pollution(),50)
    hall_pose((-225,620,180),(0,0,397))
    yield from frames(6)
    yield from use()
    yield from phase("TRACKING")
    trace = unreal.SystemLibrary.line_trace_single(world,hall_xyz(0,550,450),hall_xyz(0,0,450),
                  unreal.TraceTypeQuery.ECC_VISIBILITY,True,[pawn],unreal.DrawDebugTrace.NONE,False)
    check("weapon query core",trace.to_dict()["hit_component"].get_name() if trace else None,"Core")
    low = unreal.SystemLibrary.line_trace_single_by_profile(world,hall_xyz(0,550,180),hall_xyz(0,0,180),
                  "Pawn",False,[pawn],unreal.DrawDebugTrace.NONE,False)
    check("walk under guardian",not low or not low.to_dict()["blocking_hit"],True)
    hall_pose((-120,850,180),(0,0,405))
    yield from shot("Warden",True,16)
    yield from shot("WardenPortrait",False,5)
    yield from phase("CHARGING")
    hall_pose((-120,850,180),(0,500,57))
    yield from shot("Warning",True,5)
    hp=pc.get_expedition_loadout().get_health()
    yield from until(lambda:basin.get_integrity()==2,"first hit",18)
    check("pulse reaches player HP",pc.get_expedition_loadout().get_health(),hp-16.)
    yield from phase("DORMANT",15)
    check("lost challenge keeps power",basin.get_relays(),2)
    check("no boss after defeat",len(actors(world,unreal.EclipseWarden)),0)
    hall_pose((-225,620,180),(0,0,397))
    yield from frames(6)
    yield from use()
    yield from phase("TRACKING")
    hall_pose((0,1200,190),(0,0,225))
    yield from phase("DORMANT")
    check("exit resets",basin.get_seals(),3)
    hall_pose((-225,620,180),(0,0,397))
    yield from frames(10)
    yield from use()
    yield from phase("TRACKING")
    for count in (3,2,1):
        yield from phase("CHARGING")
        hall_pose((-710 if count!=2 else 610,175,182),(0,0,367))
        yield from phase("EXPOSED")
        check("evade "+str(count),basin.get_integrity(),3)
        yield from use()
        check("no remote counter "+str(count),basin.get_seals(),count)
        point = basin.get_counter_point()
        if count==3:
            hall_pose((-800,565,200),(610,-260,80))
            yield from shot("Ward",True,7)
        # Counter pads already come back in world space. Only the eye height
        # and the point we look at are relative to the relocated hall.
        world_pose(unreal.Vector(point.x,point.y,hall_xyz(0,0,185).z),hall_xyz(0,0,399))
        yield from frames(4)
        yield from use()
        check("counter "+str(count),basin.get_seals(),count-1)
    yield from phase("CLEANSED")
    check("clean",basin.get_pollution(),0)
    for part in ("SM_RimVeins","SM_CitadelBlight","SM_BlightCore"):
        check("inert "+part,parts[part].is_visible(),False)
    yield from seconds(2.)
    check("guardian leaves",len(actors(world,unreal.EclipseWarden)),0)
    hall_pose((-177,598,183),(-375,590,147))
    yield from frames(6)
    before = stock.get_quantity("Water")
    fill = stock.add_resource("Seed_Carrot",stock.get_free_capacity()-2)
    yield from use()
    check("all or none",stock.get_quantity("Water"),before)
    yield from shot("Full",True)
    stock.remove_resource("Seed_Carrot",fill)
    yield from use()
    yield from phase("CLAIMED")
    yield from use()
    check("one reward",stock.get_quantity("Water"),before+3)
    check("herd budget",len(actors(world,unreal.BasinAnimal))<=24,True)
    yield from shot("Restored",True)
    for i,(name,boss,resource,reward) in enumerate([
            ("Oracle",unreal.EclipseOracle,"Water",2),("Foundry",unreal.EclipseFoundry,"Materials",3)]):
        def warp():
            unreal.SystemLibrary.execute_console_command(world,"FarmTide "+str(i+4),pc)
            yield from frames(12)
            yield from until(lambda:movement.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_WALKING,"land "+name,8)
        def trial(stage):
            yield from until(lambda:basin.get_trial_phase(i)==getattr(unreal.EclipsePhase,stage),name+" "+stage,22)
        yield from warp()
        yield from use()
        yield from trial("TRACKING")
        check("spawn "+name,len(actors(world,boss)),1)
        components=actors(world,boss)[0].get_components_by_class(unreal.StaticMeshComponent)
        check("mesh attachments "+name,all(c.get_editor_property("static_mesh") for c in components),True)
        check("not exposed "+name,basin.try_weapon_hit(actors(world,boss)[0],pawn),False)
        yield from shot(name,True,9)
        yield from shot(name+"Portrait",False,6)
        yield from until(lambda:basin.get_trial_integrity(i)==2,name+" first hit",24)
        pose((0,0,185),(0,500,172))
        yield from trial("DORMANT")
        check("withdraw "+name,len(actors(world,boss)),0)
        yield from warp()
        yield from use()
        yield from trial("TRACKING")
        for count in (3,2,1):
            yield from trial("CHARGING")
            if not i:
                pt=basin.get_trial_target(i)
                if count==3:
                    pose((9100,16610,1340),(8750,17540,1470))
                    yield from shot("Refraction",True,8)
                pose((pt.y-21000,pt.x+73000,1343),(9100,17800,1990))
                yield from until(lambda:basin.get_trial_seals(i)==count-1,"reflection",20)
            else:
                if count==3:
                    yield from shot("Hammer",True,6)
                    pose((-14670,-11665,2130),(-14500,-12400,2010))
                    yield from until(lambda:basin.get_wave_radius()>=320,"visible wave",12)
                    yield from shot("Shockwave",True,1)
                # Wait until the slower quenched wave is about 0.26 s from the capsule.
                speed=(605.-35.*count)*(.75 if basin.is_station_active(4) else 1.)
                def near_wave():
                    p=pawn.get_actor_location()-basin.get_trial_target(1)
                    return basin.get_wave_radius()>0 and math.hypot(p.x,p.y)-basin.get_wave_radius()<=.26*speed
                yield from until(near_wave,"shock front",18)
                yield from input_action(pc,"FarmBrake")
                check("jump "+str(count),movement.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_FALLING,True)
                yield from trial("EXPOSED")
                yield from use()
            check("dodge "+name+str(count),basin.get_trial_integrity(i),3)
            check("deflect "+name+str(count),basin.get_trial_seals(i),count-1)
        yield from trial("CLEANSED")
        yield from warp()
        before=stock.get_quantity(resource)
        free=stock.get_free_capacity()
        fill=stock.add_resource("Seed_Carrot",free if i else free-reward+1)
        yield from use()
        expected=unreal.EclipsePhase.CLAIMED if i else unreal.EclipsePhase.CLEANSED
        check("full warehouse "+name,basin.get_trial_phase(i)==expected,True)
        stock.remove_resource("Seed_Carrot",fill)
        yield from use()
        yield from trial("CLAIMED")
        yield from use()
        check("single reward "+name,stock.get_quantity(resource),before+reward)
        check("main unaffected "+name,basin.get_pollution(),0)
        yield from until(lambda:len(actors(world,boss))==0,"retire "+name,10)
    yield from advance(1120)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    hall_pose((4510,14500,2370),(0,0,5260))
    yield from shot("Dusk")
    pose((6200,11750,3110),(9200,18010,4200))
    yield from shot("Horizon")
    pose((-6210,-4810,3100),(-14500,-12500,6200))
    yield from shot("Stack")
    hall_pose((-355,331,249),(-1230,1850,333))
    yield from shot("Tide")
    pose((-16200,18200,1470),(-16200,24200,4320))
    yield from shot("Retreat")
    yield from until(lambda: not flock.is_actor_tick_enabled(),"migration asleep",75)
    check("all migrants retired",sum(b.get_instance_count() for b in batches),0)
    for name,result in report["routes"].items():
        check("capsule "+name,result["issue_count"],0)
    yield from stop()


def tick(dt):
    if flow.gi_running:
        return
    try:
        next(flow)
        return
    except StopIteration:
        report["result"]="PASS"
    except Exception:
        report.update(result="FAIL", error=traceback.format_exc())
        unreal.log_error(report["error"])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    unreal.unregister_slate_post_tick_callback(handle)
    (output/"main-pie.json").write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    unreal.log("CALDERA_PIE "+report["result"])
    if os.environ.get("ASHFARM_CALDERA_QUIT")=="1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop PIE before running")
flow=exercise()
handle=unreal.register_slate_post_tick_callback(tick)
