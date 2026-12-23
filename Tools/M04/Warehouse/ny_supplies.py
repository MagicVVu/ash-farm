"""Bake interior pickups in UE centimetres. Run with ordinary Python, no FBX rebuild.

Supplies.bin contains AFD1, the little-endian record count, then one RECORD
per pickup. The point is the bottom centre (of the crate when supported).
Furniture.bin uses AFF1 and the same layout, with the closed panel centre
and a final PANELS index. Empty compartments have a quantity of zero.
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
FURNITURE = OUTPUT.with_name("Furniture.bin")
RECORD = Struct("<4fBBH")
WATER, CRACKERS, APPLE, BREAD, RICE, RIFLE, AMMO, LASER, MEDKIT = range(9)
NAMES = ("Water", "Crackers", "Apple", "Bread", "Rice", "Rifle", "Ammo556", "Laser", "Medkit")
PANELS = ("Bedside", "Locker", "TV", "Press", "Trolley")


class _Survey(ny_access._Surveyor):
    """Replay parcel choices and listen for the actual furniture in ny_rooms."""

    room = None
    style = None

    def anchor(self, point, angle, step):
        east, north, height = ny_plan.world(*self.point(point))
        # Swapping author XY into UE XY also reverses the yaw.
        yaw = (180-self.yaw-angle) % 360 - 180
        t = radians(yaw)
        return dict(name=self.room, xyz=(north, east, height), yaw=yaw,
                    feet=(north-step*100*cos(t), east-step*100*sin(t), self.floor*100))

    def add(self, kind, point, angle=0, *, crate=False, step=1.15, count=None):
        anchor = self.anchor(point, angle, step)
        north, east, height = anchor["xyz"]
        if count is None:
            count = self.rng.choice((12, 18, 24)) if kind == AMMO else 1
        self.s.items.append(dict(
            **anchor, kind=NAMES[kind], count=count, support=int(crate),
            aim=(north, east, height+(56 if crate else 0)+(12, 3, 5, 5, 11, 4, 6, 5, 5)[kind])))

    def storage(self, point, angle, panel):
        if self.s.furniture is None:
            return
        # Use the closed face for stable loot, independent of loose pickups and
        # the order in which neighbouring doors were drawn. Keep tall jars out
        # of drawers, and leave space to stand behind the low radio counter.
        locker = panel == "Locker"
        if locker:
            step = 2.05 if self.style == "Radio" and not angle else 1.15
        else:
            step = .54 if panel == "Press" else .76  # Look over the extended front.
        anchor = self.anchor(point, angle, step)
        x, y, z = anchor["xyz"]
        seed = round(x)*1000003 + round(y)
        if panel in ("Press", "Trolley"):
            seed = seed*1009 + round(z)  # Separate the vertically stacked drawers.
        rng = Random(seed)
        goods = [CRACKERS, APPLE, BREAD]
        if locker:
            goods.extend((RICE, WATER, AMMO, MEDKIT))
        if self.style == "Radio":
            goods.extend((AMMO, AMMO, MEDKIT))
        elif self.style == "Pharmacy":
            goods.extend((MEDKIT, MEDKIT))
        elif self.style == "Dorm":
            goods.extend((CRACKERS, MEDKIT))
        elif panel == "Trolley":
            goods = [MEDKIT, MEDKIT, CRACKERS]
        kind = rng.choice(goods)
        count = 12 if kind == AMMO else 1
        # Only the lower four rows of the type cases can be seen into on foot.
        if panel == "Press" and (z > 130 or rng.randrange(4) != 0):
            count = 0
        elif locker and rng.randrange(5) == 0:
            count = 0
        elif panel == "Trolley" and rng.randrange(3) == 0:
            count = 0
        self.s.furniture.append(dict(**anchor, aim=anchor["xyz"], kind=NAMES[kind],
                                     count=count, panel=PANELS.index(panel)))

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
            # Aisle carts from ny_service_detail._ward. All hospital parcels
            # use the same scale, with the front just beyond the pulls.
            for side in (-1, 1):
                for i in range(3):
                    self.storage(lot.at((4.66*side, 2.39-.419, .339+.276*i)), 0, "Trolley")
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


def schedule(furniture=None):
    scene = Station()
    scene.items, scene.rooms = [], []
    scene.furniture = furniture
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
    anchors = scene.items + (furniture or [])
    assert len({tuple(map(round, row["xyz"])) for row in anchors}) == len(anchors)
    print(len(stocked), "stocked rooms,", len(missing), "torn tents")
    return scene.items


def verify(rows, furniture):
    """Check furniture support and clearance against the actual authored faces."""
    import ny_architecture
    import ny_erosion
    from ny_lift_plans import _intersects

    homes = Counter(row["name"] for row in rows if row["name"].split()[-1] in SHOPS)
    assert homes and min(homes.values()) >= 3, homes.most_common()[-5:]
    assert all(1 <= row["count"] <= 255 for row in rows)
    drawers, banks, consoles, press, carts = (
        Counter(row["name"] for row in furniture if row["panel"] == i) for i in range(len(PANELS)))
    assert set(drawers) == set(homes) and set(drawers.values()) == {1}
    assert banks and all(n in (5, 10) for n in banks.values())
    assert all(banks[name] >= 5 for name in homes if name.endswith((" Radio", " Dorm")))
    assert consoles == Counter({name: 3 for name in homes if name.endswith(" Lounge")})
    assert press and set(press.values()) == {54}
    assert set(carts) == {row["name"] for row in rows if " hospital " in row["name"]}
    assert set(carts.values()) == {6}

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

    # Check each backing face and the clear volume in front of it, even on
    # streets that turn away from the grid. Cart handles project the furthest
    # from the old fronts, leaving an 8.2 cm recess at the panel centre.
    for index, row in enumerate(furniture, len(rows)):
        y,x,z = row["xyz"]
        angle = radians(row["yaw"])
        width, depth, height = ((63,50,34.5), (60,40,198), (100,50,39),
                                (83,50,27.6), (66.5,50,20.15))[row["panel"]]
        grid.setdefault((int(x//400),int(y//400)), []).append(
            (index,x,y,z-height/2,cos(angle),sin(angle),width/2,depth,height))

    class Clearance(Station):
        def prism(self, group, mat, verts, faces):
            xs,ys,zs = zip(*verts)
            x0,x1 = min(xs)-72,max(xs)+72
            y0,y1 = min(ys)-72,max(ys)+72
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
                            if index >= len(rows):
                                if _intersects(points, (-1,0,h/2-1), (1,9,h/2+1)):
                                    supported.add(index)
                                if _intersects(points, (-w,-d,0), (w,0,h)):
                                    raise AssertionError((group,mat,furniture[index-len(rows)]))
                                continue
                            if _intersects(points, (-1,-1,-.4), (1,1,.4)):
                                supported.add(index)
                            if _intersects(points, (-w,-d,.4), (w,d,h)):
                                raise AssertionError((group,mat,rows[index]))

    scene = Clearance()
    lost_city.approach(scene)
    lost_city.buildings(scene, *ny_plan.lots())
    assert all(i in supported for i in range(len(rows))), [r for i,r in enumerate(rows) if i not in supported]
    # TV and hospital trolley fronts only exist in the nearby detail pass.
    ny_architecture.build(scene)
    missing = [r for i,r in enumerate(furniture, len(rows)) if i not in supported]
    assert not missing, missing[:5]
    wear = lost_city.District(scene, "NY_Erosion")
    for name,points in ny_access.entrances()[0].items():
        kind = name.split()[-1]
        if kind not in ("airport","camp","stadium","lookout"):
            door,inside = points[-2:]
            ny_erosion._RoomWear(wear,door,*ny_access.door_frame(kind,door,inside)).scatter(kind)
    print("Checked", len(rows), "pickup supports and", len(furniture), "panel clearances")


def encode(rows, magic, flag):
    data = bytearray(magic + len(rows).to_bytes(4, "little"))
    for row in rows:
        assert all(map(isfinite, (*row["xyz"], row["yaw"])))
        data.extend(RECORD.pack(*row["xyz"], row["yaw"], NAMES.index(row["kind"]),
                                row["count"], row[flag]))
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true",
                        help="Verify the existing schedule and mesh clearance without writing files")
    args = parser.parse_args()
    furniture = []
    rows = schedule(furniture)
    data = encode(rows, b"AFD1", "support")
    fronts = encode(furniture, b"AFF1", "panel")
    if args.check:
        assert data == OUTPUT.read_bytes(), "Rebuild Supplies.bin first"
        assert fronts == FURNITURE.read_bytes(), "Rebuild Furniture.bin first"
        verify(rows, furniture)
        return
    OUTPUT.write_bytes(data)
    FURNITURE.write_bytes(fronts)
    report = ROOT / "Saved/SupplyGround.json"
    report.parent.mkdir(exist_ok=True)
    report.write_text(json.dumps(rows, indent=2), encoding="utf-8")
    report.with_name("FurnitureGround.json").write_text(json.dumps(furniture, indent=2), encoding="utf-8")
    print(len(rows), "pickups", Counter(row["kind"] for row in rows))
    print(len(furniture), "panels", Counter(PANELS[row["panel"]] for row in furniture))


if __name__ == "__main__":
    main()
