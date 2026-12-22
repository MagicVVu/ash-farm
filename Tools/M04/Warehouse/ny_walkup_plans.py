"""Walkable residential floors, measured from the same outlines as the city mesh.

Each stop is (level, world_x, world_y, floor_z, depth, width, headroom) in
UE centimetres. The entrance is at local -X. Local +Y runs right across
the shop as viewed from the street. A floor with two wings has two stops.
"""
from collections import Counter
from functools import lru_cache
from math import ceil, cos, floor, radians, sin

import lost_city
import ny_access
import ny_housing
import ny_plan
from station_geometry import Station


SHOPS = ("Laundry", "Market", "Pharmacy", "Radio", "Kitchen",
         "Library", "Dorm", "Lounge", "Nursery", "Purifier")
SLAB = 8  # cm, top of a new floor above an existing setback plate
INSET = 22  # clear the 17 cm inward half of the coping beam


@lru_cache(maxsize=1)
def _stair_homes():
    # No mesh replay here. This runs while ny_blocks generates the mesh.
    return {(round(u.x, 5), round(u.y, 5))
            for group in ny_housing.inventory()[0].values() for u in group
            if not u.ruined and u.floors and u.style in (*ny_housing.DETACHED, "mansard")
            and u.h >= 9.8 and u.w >= 7.3}


def uses_stair(x, y, kind):
    """Query by unrotated ny_streetfront.ground_floor centre in plan metres."""
    if kind == "tenement":
        i, j = floor(x / ny_plan.DX), floor(y / ny_plan.DY)
        # ny_blocks._tenement has three shops and five rotating roof types.
        unit = floor(3 * (x / ny_plan.DX - i))
        return (i + 2 * j + unit) % 5 == 1  # mansard
    return kind in ("row", "house") and (round(x, 5), round(y, 5)) in _stair_homes()


class _Survey(ny_access._Surveyor):
    """Capture the podium followed by each occupied crown in generation order."""

    def shopfront(self, kind, style, x, y, w, h, z, blown, old_sign, wall):
        if kind in ("row", "house", "tenement"):
            self.crowns = []
            self.s.walkups.append((self.group[3:], kind, style, x, y, w, h, z, self.yaw, self.crowns))

    def masonry(self, a, b, base, roof, wall, pitch, side, residential):
        # The podium is handled below. _storeys supplies the actual outline,
        # including mirrored concavities, offsets and separate split wings.
        if not residential or base <= 3.85:
            return
        assert abs(pitch - 3.1) < .0001
        if side == 0:
            self.crowns.append((round(base * 100), round(roof * 100), []))
        self.crowns[-1][2].append(a)


def _rectangle(points):
    """Largest axis-aligned indoor rectangle for a wing, court or cut corner.

    All outlines have a single continuous vertical interval at each x. Across
    each strip between vertices both limits are linear, so the endpoints
    suffice. Also test intermediate cuts on the two sloping corner walls.
    """
    edges = list(zip(points, points[1:] + points[:1]))
    breaks = {u for u, _ in points}
    for (x, y), (u, v) in edges:
        if x != u and y != v:
            n = ceil(abs(u - x) / 10)
            breaks.update(x + i * (u - x) / n for i in range(1, n))
    xs = sorted(breaks)
    strips = []
    for left, right in zip(xs, xs[1:]):
        limits = []
        for (x, y), (u, v) in edges:
            if min(x, u) <= left and right <= max(x, u):
                limits.append([y + (v - y) * (t - x) / (u - x) for t in (left, right)])
        low, high = sorted(limits, key=sum)
        strips.append((max(low), min(high)))
    best = 0
    for i, left in enumerate(xs[:-1]):
        bottom, top = strips[i]
        for j in range(i, len(strips)):
            right = xs[j + 1]
            bottom = max(bottom, strips[j][0])
            top = min(top, strips[j][1])
            width, depth = right - left - 2 * INSET, top - bottom - 2 * INSET
            if min(width, depth) > 0 and width * depth > best:
                best = width * depth
                rectangle = ((bottom + top) / 2, (left + right) / 2, depth, width)
    assert best, points
    return rectangle


def plans():
    """Yield (building, intermediate_faces). Each face is (absolute_z, local_XY_loop).

    Faces include both skins of the ceiling cornices, plus the wall caps where
    they differ. Coincident top and bottom faces share one entry. The roof
    above the last floor and the common ground ceiling at 318 are excluded.
    """
    scene = Station()
    scene.walkups = []
    lost_city.buildings(scene, *ny_plan.lots(), _Survey)
    for district, kind, style, x, y, w, h, z, yaw, crowns in scene.walkups:
        historic = kind == "tenement"
        first, pitch = (385, 320) if historic else (360, 310)
        podium = round(z * 100)
        if podium == first:
            continue  # single-storey detached house
        assert podium > first and (podium - first) % pitch == 0
        cy, cx, _ = ny_plan.world(x, y)
        depth, width = round(h * 100, 3), round(w * 100, 3)
        stops = [(1, cx, cy, 14, depth, width, 304)]
        faces = []
        underside = podium - (5 if historic else 1)
        for i, base in enumerate(range(first, podium, pitch), 2):
            top = min(underside, base + pitch - SLAB)
            stops.append((i, cx, cy, base, depth - 2 * INSET, width - 2 * INSET, top - base))

        def box(d, w):
            return [(i * d / 2, j * w / 2) for i, j in ((-1, -1), (-1, 1), (1, 1), (1, -1))]

        if crowns:
            plate = box(depth + (71 if historic else 41), width + (16 if historic else 41))
            faces.extend(((underside, plate), (podium, box(depth, width)),
                          (podium + (33 if historic else 27), plate)))

        aligned = True
        c, s = cos(radians(-yaw)), sin(radians(-yaw))
        next_level = len(stops) + 1
        previous = None
        for low, high, outline in crowns:
            assert (high - low) % 310 == 0
            points = [(round((u - x) * 100, 5), round((v - y) * 100, 5)) for u, v in outline]
            a, b, d, w = _rectangle(points)
            aligned &= len(points) == 4 and abs(a) < .001 and abs(b) < .001
            if previous and previous[0] != low:
                _, last, poly = previous
                assert low == last + 22
                faces.extend(((last, poly), (low, poly)))
                next_level = stops[-1][0] + 1
            poly = [(v, u) for u, v in points]
            faces.append((low, poly))
            previous = low, high, poly
            for level, base in enumerate(range(low, high, 310), next_level):
                stops.append((level, round(cx + c * a - s * b, 4), round(cy + s * a + c * b, 4),
                              base + SLAB, round(d, 3), round(w, 3), 310 - SLAB))
        stops.sort(key=lambda row: row[0])
        stair = uses_stair(x, y, kind)
        assert stair == (aligned and depth >= 980 and width >= 730), (district, x, y)
        yield dict(name=f"{district} / {SHOPS[style]}", kind=0 if stair else 1,
                   style=style, yaw=-yaw, stops=stops), faces


def buildings():
    for building, _ in plans():
        yield building


if __name__ == "__main__":
    rows = list(buildings())
    print(len(rows), "walk-ups", Counter(b["kind"] for b in rows),
          sum(b["stops"][-1][0] - 1 for b in rows), "upper floors",
          sum(len(b["stops"]) - 1 for b in rows), "upper stops")
