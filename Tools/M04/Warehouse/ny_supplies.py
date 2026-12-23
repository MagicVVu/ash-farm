"""Bake interior pickups in UE centimetres. Run with ordinary Python, no FBX rebuild.

Supplies.bin contains AFD1, the little-endian record count, then one RECORD
per pickup. The point is the bottom centre (of the crate when supported).
Local +Y runs along the counter and the item's front faces local -X.
"""
import argparse
from collections import Counter
import json
from math import cos, sin, radians, isfinite, hypot
from pathlib import Path
from random import Random
from struct import Struct

import lost_city
import ny_access
import ny_plan
from ny_services import _Lot
from ny_walkup_plans import SHOPS
from station_geometry import Station


ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "Content/0_/Glazing/Supplies.bin"
RECORD = Struct("<4fBBH")
WATER, CRACKERS, APPLE, BREAD, RICE, RIFLE, AMMO, LASER, MEDKIT = range(9)
NAMES = ("Water", "Crackers", "Apple", "Bread", "Rice", "Rifle", "Ammo556", "Laser", "Medkit")


class _Survey(ny_access._Surveyor):
    """Replay parcel choices and listen for the actual furniture in ny_rooms."""

    room = None
    style = None

    def add(self, kind, point, angle=0, *, crate=False, step=1.15, count=None):
        east, north, height = ny_plan.world(*self.point(point))
        # Swapping author XY into UE XY also reverses the yaw.
        yaw = (180-self.yaw-angle) % 360 - 180
        t = radians(yaw)
        if count is None:
            count = self.rng.choice((12, 18, 24)) if kind == AMMO else 1
        self.s.items.append(dict(
            name=self.room, kind=NAMES[kind], count=count, support=int(crate),
            xyz=(north, east, height), yaw=yaw,
            feet=(north-step*100*cos(t), east-step*100*sin(t), self.floor*100),
            aim=(north, east, height+(56 if crate else 0)+(12, 3, 5, 5, 11, 4, 6, 5, 5)[kind])))

    def entry(self, kind, *points):
        x, y, self.floor = points[-2]
        self.style = None
        self.door = x, y
        seed = round(x*100)*1000003 + round(y*100)
        self.rng = Random(seed)
        # Stock new surfaces without changing the original per-door choices.
        self.pantry = Random(seed ^ 0x714B)
        self.room = f"{self.group} {self.lot} {kind} {len(self.s.rooms)}"
        self.s.rooms.append(self.room)
        if kind.startswith(("row_", "tower_", "house_", "tenement_")):
            self.style = SHOPS[int(kind.rsplit("_", 1)[1])]
            self.room += " " + self.style
            self.s.rooms[-1] = self.room
        elif kind == "quarantine":
            # Right end of the sampling desk, clear of the register forms.
            self.add(AMMO, (x-1.27, y+3.54, self.floor+1.195))
            self.add(WATER, (x-1.86, y+3.71, self.floor+1.195))
        elif kind in ("empire", "chrysler", "wtc", "flatiron", "times", "camp", "lookout"):
            self.style = kind
        else:
            self.civic(kind)

    def block(self, mat, center, size, rot=(0, 0, 0), bevel=0):
        if self.style is None:
            return
        x, y, z = center
        t = radians(rot[2])

        def top(kind, u, v, dz=None, turn=0, step=1.15, count=None):
            self.add(kind, (x+u*cos(t)-v*sin(t), y+u*sin(t)+v*cos(t),
                            z+(size[2]/2 if dz is None else dz)), rot[2]+turn, step=step, count=count)

        # Desks have different depths in the room and turn independently of
        # the house. Keep the register, open book, cups and plants uncovered.
        use = self.style
        choose = self.rng.choice
        stock = self.pantry.choice
        if size == (2.62, 1.02, .12):
            if use == "Market":
                top(choose((RICE, BREAD)), -1.06, -.29)
                top(APPLE, -.56, -.36)
                top(choose((CRACKERS, WATER)), -.07, -.18)
                top(stock((BREAD, RICE, CRACKERS)), 1.10, -.29, count=3)
                top(WATER, 1.08, .14, count=2)
            elif use == "Kitchen":
                # Keep the QA viewpoint in the gap between the bench and the stairs.
                top(choose((RICE, BREAD)), -.23, -.18, step=1.35)
                top(choose((WATER, APPLE)), .19, -.12, step=1.40)
                top(stock((APPLE, WATER)), -1.04, .21, count=2)
                top(stock((CRACKERS, RICE)), 1.05, .22, count=2)
            elif use == "Laundry":
                top(choose((WATER, CRACKERS)), choose((.28, .83)), -.25)
                top(stock((APPLE, WATER)), .0, -.26, count=2)
                top(stock((BREAD, CRACKERS)), 1.14, -.21, count=2)
            elif use == "Library":
                top(choose((WATER, CRACKERS, APPLE)), .37, -.27)
                top(stock((BREAD, CRACKERS)), 1.07, -.27, count=2)
                top(WATER, -.04, -.39, count=2)
            elif use == "Nursery":
                top(WATER, 1.06, -.22)
                top(stock((RICE, APPLE)), -1.06, -.26, count=2)
                top(WATER, -.13, -.24, count=2)
        elif use == "Lounge" and size == (1.33, .74, .44):
            top(choose((CRACKERS, APPLE, BREAD)), .13, -.245, step=.8)
            top(WATER, -.53, -.18, step=.8, count=2)
            top(stock((APPLE, CRACKERS)), .49, -.217, step=.8, count=2)
        elif use == "Pharmacy" and size == (2.37, .92, .14):
            top(WATER, .43, -.27)
            # Exposed end of the triage bed, beside the draped linen.
            top(MEDKIT, -1.09, -.17, turn=90)
        elif use == "Radio" and size == (1.39, .74, .72):
            top(choose((AMMO, CRACKERS, WATER, WATER)), -.29, -.11)
            top(AMMO, .37, -.17, count=12)
            top(stock((MEDKIT, WATER)), .27, .16)
        elif use == "Purifier" and size == (.54, .41, .64) and mat == "olive":
            # The exposed front lip of the decanting bench.
            top(WATER, 0, -.298, -.32)
            top(WATER, .72, -.298, -.32)
            top(WATER, -.72, -.298, -.32, count=3)
            top(WATER, 1.44, -.298, -.32, count=3)
        elif size == (.086, .086, .38) and mat == "dark":
            # Base of the bedside lamp is the cabinet top in every home.
            if use == "Dorm" or self.rng.randrange(5) == 0:
                top(choose((WATER, CRACKERS, APPLE)), .219, -.225, -.19)
            else:
                top(stock((WATER, BREAD, RICE, CRACKERS)), .218, -.215, -.19, count=2)
            # A travel ration on the opposite corner of every bedside table.
            top(stock((CRACKERS, APPLE, BREAD)), -.211, -.21, -.19, count=2)
            if use == "Dorm" or self.pantry.randrange(3) == 0:
                spare = stock((MEDKIT, WATER, AMMO))
                top(spare, -.226, .20, -.19, count=12 if spare == AMMO else 1)
        elif use == "empire" and size == (6.35, 1.23, .12):
            top(WATER, .38, -.24)
            top(CRACKERS, -.04, -.32)
        elif use == "chrysler" and mat == "steel" and size == (1.56, .89, .11):
            top(choose((AMMO, WATER)), .52, -.23)
        elif use == "wtc" and size == (1.46, 2.65, .17):
            # One guarded console in the communications hub.
            if not self.placed() and x < self.door[0]:
                top(LASER, .59, -.18, turn=90)
        elif use == "flatiron" and size == (1.17, 1.76, .11) and not self.placed():
            top(APPLE, .22, -.48, turn=90)
        elif use == "times" and size == (5.78, 1.48, .12):
            self.floor = .29  # Step onto the stage.
            top(WATER, -2.14, -.39)
            top(CRACKERS, 1.94, -.38)
        elif use == "camp" and size == (2.62, .84, .18) and not self.placed():
            self.floor = z-.44+.1185  # Tent floor, above the outside path.
            top(choose((RICE, BREAD, WATER)), -.49, .12, turn=180)
        elif use == "lookout" and size == (3.47, .92, .14):
            # Dispatch map and radio occupy most of the desk. Keep the
            # long gun in its own case against the east cabin wall.
            top(AMMO, -1.43, .11, turn=180, step=1.83)
            self.add(RIFLE, (x+1.39, y+1.45, self.floor), -90, crate=True)

    def placed(self):
        return self.s.items and self.s.items[-1]["name"] == self.room

    def civic(self, kind):
        # Public rooms in ny_civic_rooms use plot-local metres and a
        # different scale from street shops. Reconstruct the matching _Lot.
        i, j = self.lot
        cols, rows, design = self.s.parcels[self.lot]
        width, depth = {"airport": (180,108), "stadium": (84,68)}.get(design, (36,28))
        scale = min((ny_plan.DX*cols-14)/width, (ny_plan.DY*rows-14)/depth)
        lot = _Lot(self, self.rng, self.group, *ny_plan.metres((i+cols/2,j+rows/2)), scale)

        def put(item, x, y, z=1.26, turn=0, crate=False, step=1.15):
            self.add(item, lot.at((x, y, z)), turn, crate=crate, step=step)

        if kind == "police":
            # Evidence returned to the dispatch desk. Leave the screen,
            # paperwork and holding-cell entrance clear.
            put(RIFLE, -.03, 6.29)
            put(AMMO, -2.29, 6.32)
            put(AMMO, 7.42, -2.96)
        elif kind == "hospital":
            put(WATER, -1.92, 8.02)
            put(WATER, .09, 8.16)
            put(MEDKIT, -1.54, 8.02)
        elif kind == "school":
            put(APPLE, -4.28, -.55, .905, 180, step=.96)
            put(CRACKERS, 2.51, 5.28, .905, 180)
        elif kind == "shelter":
            put(WATER, 1.4, 8.45)
            put(BREAD, 2.99, 8.51)
            put(RICE, -9.97, -4.13, 1.21)
        elif kind == "fire":
            put(WATER, .1, 9.72, .04, crate=True)
        elif kind == "water":
            put(WATER, -9.66, 8.03)
            put(WATER, -7.89, 8.11)
        elif kind in ("waste", "power"):
            put(self.rng.choice((WATER, CRACKERS)), -9.66, 8.03)
        elif kind == "market":
            # Food counter and strapped grain cargo at the relief market.
            put(BREAD, -7.05, 8.88, step=.76)
            put(APPLE, -6.47, 8.79, step=.68)
            # The torn eastern shutter leaves rubble in the front aisle.
            put(CRACKERS, 7.05, 8.91, step=-1.32)
            put(RICE, 9.06, 9.9, 1.20)
        elif kind == "depot":
            put(RICE, -13.12, -1.79, 1.46)
            put(WATER, -1.62, -1.81, 1.46)
        elif kind == "repairs":
            put(AMMO, 7.33, 8.85, 1.34)
            put(self.rng.choice((RIFLE, WATER, CRACKERS)), 8.28, 8.91, 1.34)
        elif kind == "station":
            put(CRACKERS, -8.87, 8.42)
            put(WATER, 4.01, 8.41)
        elif kind == "cityhall":
            put(WATER, -3.29, 4.22, .625, 180)
        elif kind == "theatre":
            put(CRACKERS, -2.32, -3.78, .65, 180, step=.85)
            put(WATER, 3.68, 2.63, .65, 180)
        elif kind == "airside":
            put(WATER, 8.49, 23.48)
            put(CRACKERS, -8.49, 23.51)
        elif kind == "airport":
            put(APPLE, -8.04, 35.41, .625, 180)
            put(BREAD, 8.81, 35.44, .625, 180)
        elif kind == "control_tower":
            put(AMMO, 61.75, 29.01)
        elif kind == "stadium":
            self.floor = lot.at((0, 0, .092))[2]
            put(WATER, 16.48, -5.93, .625, 180)


def schedule():
    scene = Station()
    scene.items, scene.rooms = [], []
    cells, scene.parcels = ny_plan.lots()
    lost_city.buildings(scene, cells, scene.parcels, _Survey)
    # lost_city.approach uses the standard District for the two quarantine
    # huts. Reuse its recorded thresholds rather than duplicating the route.
    scene.doorways = []
    lost_city.approach(scene)
    for group, _, kind, points in scene.doorways:
        _Survey(scene, group).entry(kind, *points)
    stocked = {row["name"] for row in scene.items}
    missing = set(scene.rooms) - stocked
    assert all(" camp " in n for n in missing), sorted(missing)
    # Runtime collection keys use centimetre precision.
    assert len({tuple(map(round, row["xyz"])) for row in scene.items}) == len(scene.items)
    print(len(stocked), "stocked rooms,", len(missing), "torn tents")
    return scene.items


def verify(rows):
    """Check furniture support and clearance against the actual authored faces."""
    import ny_architecture
    import ny_erosion
    from ny_lift_plans import _intersects

    homes = Counter(row["name"] for row in rows if row["name"].split()[-1] in SHOPS)
    assert homes and min(homes.values()) >= 3, homes.most_common()[-5:]
    assert all(1 <= row["count"] <= 255 for row in rows)

    # Conservative boxes around CitySupplyArt, in cm along UE XYZ.
    sizes = ((12,12,26), (13,23,6), (12,12,13), (15,26,11),
             (18,24,26), (23,86,10), (18,25,12), (23,86,10), (16,24,10))
    grid, supported = {}, set()
    for index, row in enumerate(rows):
        y,x,z = row["xyz"]  # Mesh vertices are in author XY order.
        angle = radians(row["yaw"])
        d,w,h = sizes[NAMES.index(row["kind"])]
        if row["support"]:
            d,w,h = 60,96,h+56
        # Check neighbouring pickups too, including across grid boundaries.
        # Circumscribed circles cover any counter or crate orientation.
        j,k = int(x//400),int(y//400)
        radius = hypot(w,d)/2
        for cell_x in range(j-1,j+2):
            for cell_y in range(k-1,k+2):
                for i,a,b,t,_,_,u,v,height in grid.get((cell_x,cell_y), ()):
                    if t < z+h and z < t+height:
                        assert hypot(x-a,y-b) >= radius+hypot(u,v), (rows[i],row)
        grid.setdefault((j,k), []).append(
            (index,x,y,z,cos(angle),sin(angle),w/2,d/2,h))

    class Clearance(Station):
        def prism(self, group, mat, verts, faces):
            xs,ys,zs = zip(*verts)
            x0,x1 = min(xs)-60,max(xs)+60
            y0,y1 = min(ys)-60,max(ys)+60
            z0,z1 = min(zs),max(zs)
            for j in range(int(x0//400), int(x1//400)+1):
                for k in range(int(y0//400), int(y1//400)+1):
                    for index,x,y,z,c,s,w,d,h in grid.get((j,k), ()):
                        if not (x0<x<x1 and y0<y<y1 and z0<z+h and z1>z-.4):
                            continue
                        local = [((a-x)*c-(b-y)*s,(a-x)*s+(b-y)*c,t-z)
                                 for a,b,t in verts]
                        for face in faces:
                            points = [local[v] for v in face]
                            if _intersects(points, (-1,-1,-.4), (1,1,.4)):
                                supported.add(index)
                            if _intersects(points, (-w,-d,.4), (w,d,h)):
                                raise AssertionError((group,mat,rows[index]))

    scene = Clearance()
    lost_city.approach(scene)
    lost_city.buildings(scene, *ny_plan.lots())
    assert len(supported) == len(rows), [r for i,r in enumerate(rows) if i not in supported]
    ny_architecture.build(scene)
    wear = lost_city.District(scene, "NY_Erosion")
    for name,points in ny_access.entrances()[0].items():
        kind = name.split()[-1]
        if kind not in ("airport","camp","stadium","lookout"):
            door,inside = points[-2:]
            ny_erosion._RoomWear(wear,door,*ny_access.door_frame(kind,door,inside)).scatter(kind)
    print("Checked", len(rows), "supports and clearances")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true",
                        help="Verify the existing schedule and mesh clearance without writing files")
    args = parser.parse_args()
    rows = schedule()
    data = bytearray(b"AFD1"+len(rows).to_bytes(4, "little"))
    for row in rows:
        assert all(map(isfinite, row["xyz"]))
        data.extend(RECORD.pack(*row["xyz"], row["yaw"], NAMES.index(row["kind"]),
                                row["count"], row["support"]))
    if args.check:
        assert data == OUTPUT.read_bytes(), "Rebuild Supplies.bin first"
        verify(rows)
        return
    OUTPUT.write_bytes(data)
    report = ROOT / "Saved/SupplyGround.json"
    report.parent.mkdir(exist_ok=True)
    report.write_text(json.dumps(rows, indent=2), encoding="utf-8")
    print(len(rows), "pickups", Counter(row["kind"] for row in rows))


if __name__ == "__main__":
    main()
