"""Sweep the cooked district shells in the UE editor before streaming furniture.

Measure the central route on every floor rather than sampling just a few
towers. Curbs and painted markings below 4 cm are treated as thresholds.
"""
from math import cos, sin, radians, floor as round_down
import unreal
import ny_storeys


def inspect(world):
    findings = []
    sweeps = floors = doors = 0
    for house in ny_storeys.read():
        yaw = radians(house["yaw"])
        stops = house["stops"]
        def p(stop, x, y, height):
            return unreal.Vector(stop[1]+x*cos(yaw)-y*sin(yaw),
                                 stop[2]+x*sin(yaw)+y*cos(yaw),height+100)

        def sweep(index, a, b):
            nonlocal sweeps
            sweeps += 1
            result = unreal.SystemLibrary.capsule_trace_single_by_profile(
                world, a, b, 42, 96, "Pawn", False, [], unreal.DrawDebugTrace.NONE, False)
            hit = result.to_dict() if result else None
            if hit and hit["blocking_hit"]:
                actor = hit["hit_actor"]
                findings.append(dict(building=house["name"], index=index, a=[a.x,a.y,a.z],
                                     b=[b.x,b.y,b.z], actor=actor.get_actor_label() if actor else "?"))

        for i, floor in enumerate(stops):
            floors += 1
            z,depth,width = floor[3:6]
            if i:
                # Same bays as FFitOut::Rooms. Trace each doorway against
                # authored beams and the exterior before streaming the
                # partitions. PIE then checks occupied rooms with furniture.
                hall = 205 if house["kind"] else 240
                bays = max(1, round_down((depth-32)/505+.5))
                pitch = (depth-32)/bays
                if width*.5-hall-27>=210 and pitch>=275:
                    for side in (-1,1):
                        for j in range(bays):
                            x = (j+.5-bays*.5)*pitch
                            sweep(i,p(floor,x,side*(hall-60),z),p(floor,x,side*(hall+95),z))
                            doors += 1
            if house["kind"]:
                sweep(i, p(floor,0,0,z), p(floor,-(80 if i else 42),0,z))
                continue
            if not i:
                sweep(i,p(floor,-floor[4]/2-30,0,z),p(floor,-185,0,z))
                continue
            a = stops[i-1][3]
            path = [(-180,-60,a),(-120,-60,a),(134,-60,(a+z)/2),(192,-60,(a+z)/2),
                    (192,60,(a+z)/2),(134,60,(a+z)/2),(-120,60,z),(-195,60,z),(-195,-60,z)]
            for left,right in zip(path,path[1:]):
                sweep(i,p(floor,*left),p(floor,*right))
    return dict(stops=floors,doors=doors,sweeps=sweeps,blocked=len(findings),examples=findings[:30])
