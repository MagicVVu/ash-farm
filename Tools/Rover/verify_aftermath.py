"""Main PIE checks for the kerbside debris and burned vehicles."""
from pathlib import Path
import math
import re
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root/"Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():", 1)[0])
output = root/"Saved/Aftermath"
V = unreal.Vector


def street_axes():
    data = (root/"Source/AshFarm/Private/CityRoads.inl").read_text()
    edges = data.split("FSegment Segments[] = {")[1].split("};")[0]
    lines = [tuple(map(int,row.split(",")))[:4] for row in re.findall(r"\{([0-9,-]+)\}", edges)]
    crossings = (root/"Source/AshFarm/Private/CityCrossings.inl").read_text()
    for row in re.findall(r"\{([0-9,-]+)\}", crossings):
        x,y,u,v = map(int,row.split(","))
        lines.append((x,y,u-x,v-y))
    grid = {}
    for x, y, dx, dy in lines:
        for i in range((min(x,x+dx)-950)//2000, (max(x,x+dx)+950)//2000+1):
            for j in range((min(y,y+dy)-950)//2000, (max(y,y+dy)+950)//2000+1):
                grid.setdefault((i,j), []).append((x,y,dx,dy))
    return grid


def nearest(grid, p):
    def foot(segment):
        x, y, dx, dy = segment
        t = max(0, min(1, ((p.x-x)*dx + (p.y-y)*dy)/(dx*dx+dy*dy)))
        return V(x+t*dx, y+t*dy, p.z)
    candidates = grid[(p.x//2000,p.y//2000)]
    return min(map(foot, candidates), key=lambda pt: (pt-p).length())


def lane_clearance(grid, pose, length, width):
    # Cover the entire rotated collision box with overlapping circles. The
    # half-diagonal of each slice makes this a lower bound even near a bend.
    count = math.ceil(length/40)
    radius = math.hypot(length/count*pose.scale3d.x, width*pose.scale3d.y)/2
    centres = (pose.transform_location(V(length*((i+.5)/count-.5),0,0)) for i in range(count))
    return min((p-nearest(grid,p)).length() for p in centres) - radius


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    world, pc, _, mode = yield from start()
    mode.speed(1)
    host, = [a for a in actors(world, unreal.Actor) if a.actor_has_tag("StreetAftermath")]
    parts = host.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent)
    check("three rubble meshes and two burned cars",len(parts),5)
    local = [c for c in host.get_components_by_class(unreal.InstancedStaticMeshComponent)
             if c.component_has_tag("StreetDetail")]
    if local:
        check("five mobile visual batches",len(local),5)
        report["local_instances"] = {}
    batches = []
    grid = street_axes()
    margin = float("inf")
    for part in parts:
        wreck = part.component_has_tag("StreetWreck")
        items = [part.get_instance_transform(i,True) for i in range(part.get_instance_count())]
        items.sort(key=lambda pose:pose.translation.length())
        size = (428,174) if wreck else (169,89)
        for pose in items:
            margin = min(margin, lane_clearance(grid, pose, *size))
        batches.append((wreck,items))
        check("batch has local detail "+part.get_name(),len(items)>10,True)
        p = items[0].translation
        hit = unreal.SystemLibrary.line_trace_single(world,p+V(0,0,180),p+V(0,0,2),
            unreal.TraceTypeQuery.ECC_VISIBILITY,True,[],unreal.DrawDebugTrace.NONE,False)
        data = hit.to_dict() if hit else {}
        check("blocks visibility "+part.get_name(),bool(data.get("blocking_hit") and data.get("hit_component")==part),True)

    report["minimum_lane_radius_cm"] = round(margin,1)
    check("centre lane clear", margin>170,True)
    # Include the ends of the live cars where a residential street curves
    # away from the line of the parking bay. Buses are 244 cm wide.
    parked = []
    for car in actors(world, unreal.GreylineRover):
        if str(car.get_vehicle_type()) not in ("Taxi", "Police", "Sedan", "Van", "Bus"):
            continue
        hull = car.get_component_by_class(unreal.BoxComponent)
        half = hull.get_unscaled_box_extent()
        parked.append(lane_clearance(grid, car.get_actor_transform(), half.x*2, half.y*2))
    report["parked_lane_radius_cm"] = round(min(parked),1)
    check("parked cars leave a bus width clear",min(parked)>122,True)
    for kind, name in ((True,"wrecks"),(False,"piles")):
        points = [t.translation for wreck,items in batches if wreck==kind for t in items]
        report[name] = len(points)
        report[name+"_within_200m"] = sum(p.length()<20000 for p in points)
        check(name+" near the farm",report[name+"_within_200m"]>0,True)
        check(name+" outside farm approaches",all(p.x < -11800 or p.x > 7700 or abs(p.y)>6500 for p in points),True)
    pawn = unreal.GameplayStatics.get_player_pawn(world,0)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from input_action(pc,"FarmFirstPersonView")
    ui = pc.get_editor_property("terminal")
    ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
    unreal.SystemLibrary.execute_console_command(world,"showhud",pc)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    arm = pawn.get_component_by_class(unreal.SpringArmComponent)
    move.stop_movement_immediately()
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    if local:
        # The protected farm can legitimately have no debris in range. Check
        # against the actual start location instead of requiring a minimum.
        yield from frames(24)
        origin = pawn.get_actor_location()
        count = sum(c.get_instance_count() for c in local)
        report["local_instances"]["farm"] = count
        required = sum((pose.translation-origin).length() < (7200 if wreck else 6000)
                       for wreck,items in batches for pose in items)
        check("farm visual coverage",required<=count<100,True)
    report["views"] = {}
    for i,(wreck,items) in enumerate(batches):
        p = items[0].translation
        side = nearest(grid,p)-p
        side = side*(1/side.length())
        forward = V(-side.y,side.x,0)
        for suffix, minute, along in (("Day",720,1),("Dusk",1060,-1)):
            state.set_editor_property("minute",minute)
            eye = p + side*(421 if wreck else 332) + forward*(462 if wreck else 324)*along + V(0,0,159)
            target = p + V(0,0,73 if wreck else 43)
            pawn.set_actor_location(eye - V(0,0,68),False,True)
            arm.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye,target),False,True)
            if local:
                def displayed():
                    return any((c.get_instance_transform(j,True).translation-p).length()<1
                               for c in local for j in range(c.get_instance_count()))
                yield from until(displayed, "mobile view loaded " + str(i), 6)
            yield from frames(12)
            label = ("Wreck" if wreck else "Rubble")+str(i)+suffix
            if local:
                count = sum(c.get_instance_count() for c in local)
                report["local_instances"][label] = count
                check(label+" limited street detail",0<count<100,True)
            report["views"][label] = dict(eye=eye.to_tuple(), target=target.to_tuple())
            yield from shot(ui,label)
    yield from stop()


exec("def tick(dt):" + harness.split("def tick(dt):", 1)[1])
