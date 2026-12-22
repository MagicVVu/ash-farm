"""Bake the occupied bands of the city in UE cm. No Blender or UE dependency."""
from collections import Counter
from math import isfinite, radians, cos, sin
from pathlib import Path
import struct

import ny_walkup_plans
import ny_lift_plans

ROOT = Path(__file__).resolve().parents[3]
FILE = ROOT / "Content/0_/Glazing/Storeys.bin"
# Header, a per-building prefix, then that building's stops in ascending order.
HEADER = struct.Struct("<4sII")
BUILDING = struct.Struct("<48sfBBH")
STOP = struct.Struct("<i6f")


def plans():
    for b in ny_walkup_plans.buildings():
        if len(b["stops"]) < 2:
            continue
        if b["kind"] == 1:
            # Street lifts are open transfer pads. Keep the original central
            # corridor passable and the controls visible from the shop door.
            n,x,y,z,d,w,h = b["stops"][0]
            t = radians(b["yaw"])
            u = 222 - d/2
            b["stops"][0] = (n,x+u*cos(t),y+u*sin(t),z,d,w,h)
        yield b
    yield from ny_lift_plans.buildings()


def read():
    with FILE.open("rb") as f:
        magic, count, total = HEADER.unpack(f.read(HEADER.size))
        assert magic == b"AFS1"
        for _ in range(count):
            name, yaw, kind, style, n = BUILDING.unpack(f.read(BUILDING.size))
            stops = [STOP.unpack(f.read(STOP.size)) for _ in range(n)]
            total -= n
            yield dict(name=name.rstrip(b"\0").decode(),yaw=yaw,kind=kind,style=style,stops=stops)
        assert total == 0 and not f.read(1)


def main():
    buildings = list(plans())
    total = sum(len(b["stops"]) for b in buildings)
    data = bytearray(HEADER.pack(b"AFS1",len(buildings),total))
    for b in buildings:
        stops = b["stops"]
        label = b["name"].encode("ascii")
        assert 0<len(label)<48 and 2<=len(stops)<=128
        assert stops[0][0]==1 and set(p[0] for p in stops)==set(range(1,stops[-1][0]+1))
        data += BUILDING.pack(label,b["yaw"],b["kind"],b["style"],len(stops))
        for i,p in enumerate(stops):
            n,x,y,z,d,w,h = p
            assert all(map(isfinite,p)) and h>=205 and min(d,w)>300, (b["name"],p)
            if i and b["kind"]==0:
                prev = stops[i-1]
                assert abs(x-prev[1])+abs(y-prev[2])<.1 and 270<z-prev[3]<390, (p,prev)
                assert d>830 and w>600, p
            data += STOP.pack(*p)
    FILE.parent.mkdir(parents=True,exist_ok=True)
    FILE.write_bytes(data)
    assert len(list(read()))==len(buildings)
    for k in range(5):
        subset=[b for b in buildings if b["kind"]==k]
        print(k,len(subset),"buildings", sum(b["stops"][-1][0]-1 for b in subset),"upper floors",
              sum(len(b["stops"])-1 for b in subset),"upper spaces")
    print("AFS1",len(buildings),total,Counter(b["style"] for b in buildings))
    print("Near the farm")
    for k in range(5):
        for b in sorted((a for a in buildings if a["kind"]==k),
                        key=lambda a:sum(t*t for t in a["stops"][0][1:3]))[:2]:
            print(b["name"],b["yaw"],b["stops"][0],len(b["stops"]))


if __name__=="__main__":
    main()
