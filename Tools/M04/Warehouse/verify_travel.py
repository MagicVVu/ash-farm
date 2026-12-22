"""PIE regression for the farm, southern basin, city bridges and rail access."""
from pathlib import Path
import json
import math
import os
import sys
import time
import traceback
import unreal as ue

ed = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
game = ue.GameplayStatics
output = Path(os.environ.get("ASHFARM_TRAVEL_REPORT", Path(ue.Paths.project_saved_dir())/"travel.json"))
report = {"engine":ue.SystemLibrary.get_engine_version(), "routes":{}, "passed":False}


def wait_for(test,seconds=40):
    deadline=time.monotonic()+seconds
    while not test():
        if time.monotonic()>deadline:
            raise TimeoutError("PIE did not change state")
        yield


def frames(n):
    for _ in range(n):
        yield


def farm_walks(paths):
    q = paths["Station_Q_KINGS_HWY"]
    assert paths["NY_FarmToQ"][-1][:2] == q[0][:2]
    if ue.SystemLibrary.parse_param(ue.SystemLibrary.get_command_line(), "ClassicFarm"):
        report["layout"] = "ClassicFarm"
        for key in ("NY_FarmSouth","NY_FarmNorth","NY_FarmWest"):
            yield key, paths[key]
        yield "NY_FarmToQ", paths["NY_FarmToQ"]+q[1:]
        return

    # Farmstead.Install levels the yard. Follow its central lane, passing the
    # parked rover on the west before going through the open south gate.
    report["layout"] = "Farmstead"
    south = [(0,0,0), (0,-2250,0), (0,-6550,0), (-170,-7720,0),
             (-170,-8580,0), (0,-9110,0), paths["NY_FarmSouth"][-1]]
    yield "NY_FarmSouth", south

    # The west wall is continuous and the mill occupies the old north lane.
    # Walk the public streets to the original destinations. Every trial starts
    # inside the yard, including the uninterrupted walk up the station ramp.
    west_end = paths["NY_FarmWest"][-1]
    north_end = paths["NY_FarmNorth"][-1]
    west = south + [(west_end[0],south[-1][1],0), west_end]
    north = west + [(west_end[0],north_end[1],0), north_end]
    yield "NY_FarmWestViaSouth", west
    yield "NY_FarmNorthViaSouth", north
    yield "NY_FarmToQViaSouth", north + paths["NY_FarmToQ"][-2:] + q[1:]


def walks():
    sys.path.insert(0, str(Path(ue.Paths.project_dir())/"Tools/M04/Warehouse"))
    try:
        from verify_expedition import routes, doorways
        import ny_storeys
        paths, _ = routes()
        entries = doorways()
        walks_with_stairs = [b for b in ny_storeys.read() if b["kind"]==0]
    finally:
        sys.path.pop(0)
    # The player walks the first route directly from the level's PlayerStart.
    # Subsequent trials reset to the first world-space waypoint of each route.
    yield from farm_walks(paths)
    for name,path in paths.items():
        if name.startswith("NY_Lanes_"):
            yield name,path
    road = paths["Highway"]
    fork = road.index(paths["WestRoad"][-1])
    west = paths["BasinWest"][:-1] + paths["WestRoad"]
    for name, approach in (
        ("RefractionGate", paths["BasinNorth"][:-1]),
        ("Ark", west + road[fork-1:0:-1]),
        ("Crater", paths["BasinSouth"][:-1]),
        ("Starport", west + road[fork+1:-1]),
    ):
        yield name, approach + paths[name]
    # Walk the approach, South Yard station, both city crossings and tunnel,
    # then both halves of the broken viaduct. The sweep checks every platform.
    for key in ("NY_Approach","Station_Q_SOUTH_YARD","NY_Brooklyn","NY_MacombsDam",
                "NY_Tunnel_QueensMidtown","BridgeWest","BridgeEast"):
        yield key, paths[key]
    for key in ("GrainLiftRoom","GrainBin01","GrainBin02","GrainBin03"):
        yield key, paths[key]+paths[key][-2::-1]
    # Walk across the threshold, turn in the room and walk back to the street.
    # The pawn only teleports between buildings, never across the doorway.
    for kind in ("empire","chrysler","wtc","flatiron","times","hospital","theatre",
                 "airport","quarantine","station","school","power","police","shelter",
                 "water","waste","cityhall","market","depot","repairs","control_tower",
                 "camp","stadium","fire","house_4","tower_8","tenement_2","lookout",
                 *(f"row_{n}" for n in range(10))):
        route = next(path for name,path in entries.items() if name.endswith(" "+kind))
        if kind.startswith(("house_", "tenement_", "row_")):
            # The old centreline endpoint is now inside the stair spine.
            # Walk down the side aisle to the same depth instead. Coordinates
            # in this test are author (east, north), unlike the UE schedule.
            for home in walks_with_stairs:
                _,north,east,z,depth,_,_ = home["stops"][0]
                t = math.radians(home["yaw"])
                c,s = math.cos(t),math.sin(t)
                def local(x,y):
                    return (east+x*s+y*c,north+x*c-y*s,z)
                if math.dist(local(-depth/2,0),route[-2])<1:
                    # The tenement pharmacy has a counter on the left.
                    aisle = 216 if kind=="tenement_2" else -229
                    route = route[:-1]+[local(-318,0),local(-270,aisle),local(63,aisle)]
                    break
        yield "Interior_"+kind,route+route[-2::-1]


def test():
    if ed.get_editor_world().get_path_name().split('.')[0]!="/Game/0_/Maps/Main" or level.is_in_play_in_editor():
        raise RuntimeError("Open Main and stop Play before testing")
    trials = list(walks())
    level.editor_request_begin_play()
    yield from wait_for(lambda: ed.get_game_world() and game.get_player_pawn(ed.get_game_world(),0))
    world=ed.get_game_world()
    pc=game.get_player_controller(world,0)
    pawn=game.get_player_pawn(world,0)
    boom=pawn.get_component_by_class(ue.SpringArmComponent)
    camera=pawn.get_component_by_class(ue.CameraComponent)
    # Sample on the first frames. GreylineMovingMesh stops updating the
    # transforms of distant props after its 0.5 s visibility grace period.
    animated=game.get_all_actors_of_class(world,ue.GreylineMovingMesh)
    def orientation(actor):
        r=actor.get_actor_rotation()
        return (round(r.roll,3),round(r.pitch,3),round(r.yaw,3))
    samples=[orientation(a) for a in animated]
    yield from frames(25)
    yield from wait_for(lambda: game.get_game_state(world).get_editor_property("minute")>=361,150)
    def pose():
        return [round(boom.get_editor_property('target_arm_length'),1),
                round(boom.get_world_rotation().pitch,1),
                round(boom.get_world_rotation().yaw,1),
                round(camera.get_editor_property("field_of_view"),1)]
    inputs, = [s for s in ue.ObjectIterator(ue.EnhancedInputLocalPlayerSubsystem)
               if isinstance(s.get_outer(),ue.LocalPlayer)]
    action = ue.find_object(pc,"FarmExploreView")
    assert action, "Missing V action"
    report['farm_camera']=pose()
    inputs.inject_input_vector_for_action(action,ue.Vector(1,0,0),[],[])
    yield from frames(6)
    report['travel_camera']=pose()
    assert report['travel_camera']==[325,-7,0,90],report['travel_camera']
    game.set_global_time_dilation(world,4)
    yield from frames(25)
    report['moving']=[a.static_mesh_component.static_mesh.get_name() for a,q in zip(animated,samples)
                      if orientation(a)!=q]
    assert len(report['moving'])==5,report['moving']
    spawn = pawn.get_actor_location()
    report["spawn_feet"] = [round(spawn.y),round(spawn.x),
                            round(spawn.z-pawn.capsule_component.get_scaled_capsule_half_height())]
    # Reset only between trials. Every waypoint uses the normal destination logic.
    for index, (name, route) in enumerate(trials):
        start=route[0]
        if index:
            pawn.get_component_by_class(ue.CharacterMovementComponent).stop_movement_immediately()
            pawn.set_actor_location(ue.Vector(start[1],start[0],start[2]+125), False, True)
            # The test accepts an 80 cm arrival while the controller keeps
            # walking to within 60 cm. Cancel that stale goal before settling
            # at the next trial, or it can pull the pawn off a narrow ramp.
            assert pc.set_farm_destination(pawn.get_actor_location())
            yield from frames(12)
            p = pawn.get_actor_location()
            assert math.hypot(p.y-start[0],p.x-start[1]) < 42, (name,p,start)
        data=report['routes'][name]={"start_xy":start[:2],"reached":0,"goals":len(route)-1}
        for step,(x,y,z) in enumerate(route[1:],1):
            assert pc.set_farm_destination(ue.Vector(y,x,z))
            limit=game.get_time_seconds(world)+8+math.dist(route[step-1],route[step])/220
            while True:
                yield
                p=pawn.get_actor_location()
                data['feet']=[round(p.y),round(p.x),round(p.z-pawn.capsule_component.get_scaled_capsule_half_height())]
                if (p.x-y)**2+(p.y-x)**2<80**2 and abs(data['feet'][2]-z)<45:
                    data['reached']+=1
                    break
                if game.get_time_seconds(world)>limit:
                    data["blocked_target"] = [x,y,z]
                    break
            if "blocked_target" in data: break
        ue.log("ASHFARM_TRAVEL "+name+" "+str(data))
    game.set_global_time_dilation(world,1)
    inputs.inject_input_vector_for_action(action,ue.Vector(1,0,0),[],[])
    yield from frames(8)
    assert report['farm_camera']==pose(), "Original camera was not restored"
    level.editor_request_end_play()
    yield from wait_for(lambda: not level.is_in_play_in_editor())
    report['passed']=all(r['reached']==r['goals'] for r in report['routes'].values())
    if not report['passed']:
        raise RuntimeError("A destination could not be reached")
    ue.log("ASHFARM_TRAVEL_PASS")


def tick(delta):
    if sequence.gi_running:
        return
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        report["error"]=traceback.format_exc()
        ue.log_error(report["error"])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    ue.unregister_slate_post_tick_callback(callback)
    output.parent.mkdir(exist_ok=True,parents=True)
    output.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    ue.EditorPythonScripting.set_keep_python_script_alive(False)
    if os.environ.get("ASHFARM_TRAVEL_QUIT")=="1":
        ue.SystemLibrary.quit_editor()


ue.EditorPythonScripting.set_keep_python_script_alive(True)
sequence=test()
callback=ue.register_slate_post_tick_callback(tick)
