"""Bake the city wall finish IDs without touching FBX, Main or Windows.bin.

Run with Python, NumPy and Pillow after any change to building footprints.
The UE material reads an unfiltered linear G8 texture at full resolution:
    U = (WorldPosition.y + 62400) * 55 / (4800 * 2048)
    V = (WorldPosition.x + 24400) / (120 * 2048)
    layer = round(R * 255 / 20)
"""

import json
from math import ceil, cos, floor, radians, sin
from pathlib import Path
from random import Random
from typing import NamedTuple

import lost_city
import ny_access
import ny_plan
from station_geometry import Station


OUTPUT = Path(__file__).resolve().parents[3] / "ArtSource/Greyline/Wallcoverings/Parcels.png"
SIZE, LAYERS, STEP, SEED = 2048, 12, 20, 423
# 55 texels per 48 m block places both 33 cm alleys in a triple tenement
# on texel boundaries. A 1 m grid would split the walls of all 63 units.
DX, DY, SOUTH = ny_plan.DX / 55, 1.2, -624
PAD = 0.135  # 11.3 cm projecting piers plus a tolerance for mesh precision.


class Building(NamedTuple):
    lot: tuple
    x: float
    y: float
    w: float
    h: float
    yaw: float
    kind: str
    wall: str


def buildings():
    """Replay shopfronts to include rotated, double and historic triple lots."""
    rows = []

    class Survey(ny_access._Surveyor):
        def shopfront(self, kind, style, x, y, w, h, z, blown, old_sign, wall):
            rows.append(Building(self.lot, x, y, w, h, self.yaw, kind, wall))

    lost_city.buildings(Station(), *ny_plan.lots(), Survey)
    return rows


def farm_neighbourhood(lot):
    i, j = lot
    return 10 <= i < 16 and -14 <= j < -6


def assign(rows):
    """Shuffle the farm circuit first, balancing use and avoiding adjacent repeats."""
    rng = Random(SEED)
    capacity = ceil(len(rows) / LAYERS)
    order = sorted(range(len(rows)), key=lambda i: (not farm_neighbourhood(rows[i].lot), rng.random()))
    used = [[] for _ in range(LAYERS)]
    layers = [None] * len(rows)
    for i in order:
        x, y = rows[i].x, rows[i].y

        def score(j):
            nearest = min(((x - u) ** 2 + (y - v) ** 2 for u, v in used[j]), default=float("inf"))
            return (
                len(used[j]) < capacity,
                nearest >= 70**2,
                -len(used[j]),
                min(nearest, 85**2),
                rng.random(),
            )

        layers[i] = max(range(LAYERS), key=score)
        used[layers[i]].append((x, y))
    return layers


def raster(rows):
    """Conservatively cover every texel touched by each rotated footprint."""
    import numpy as np

    owners = np.full((SIZE, SIZE), -1, np.int32)
    for i, b in enumerate(rows):
        c, s = cos(radians(b.yaw)), sin(radians(b.yaw))
        radius = (b.w + b.h) / 2 + PAD + max(DX, DY)
        x0, x1 = floor((b.x - radius) / DX), ceil((b.x + radius) / DX)
        y0, y1 = floor((b.y - SOUTH - radius) / DY), ceil((b.y - SOUTH + radius) / DY)
        yy, xx = np.ogrid[y0:y1, x0:x1]
        u, v = DX * (xx + 0.5) - b.x, DY * (yy + 0.5) + SOUTH - b.y
        # Project half a texel onto each local axis to include partial cells.
        width = b.w / 2 + PAD + 0.5 * (abs(c) * DX + abs(s) * DY)
        depth = b.h / 2 + PAD + 0.5 * (abs(s) * DX + abs(c) * DY)
        y, x = np.nonzero((abs(c * u + s * v) <= width) & (abs(c * v - s * u) <= depth))
        x, y = x + x0, y + y0
        assert 0 <= x.min() <= x.max() < SIZE and 0 <= y.min() <= y.max() < SIZE, b
        assert (owners[y, x] == -1).all(), ("Shared wall texel", b)
        owners[y, x] = i
    return owners


def verify_static(rows, owners):
    """Check every cladding quad, including upper storeys and narrow piers."""
    import numpy as np
    import ny_architecture

    walls = []

    class Survey(Station):
        def prism(self, group, mat, verts, faces):
            if mat in ("kiln", "limewash"):
                walls.append(verts)

    ny_architecture.build(Survey())
    # The Blender source still has X east, Y north. Follow the shader's
    # float32 arithmetic before taking the nearest-neighbour texture lookup.
    p = np.asarray(walls, dtype=np.float32)
    u = (p[:, :, 0] + 62400) * 55 / (4800 * SIZE)
    v = (p[:, :, 1] + 24400) / (120 * SIZE)
    indices = owners[np.floor(v * SIZE).astype(int), np.floor(u * SIZE).astype(int)]
    assert set(indices[:, 0]) == set(range(len(rows))), "Missing static facade"
    assert (indices == indices[:, :1]).all(), "Multiple buildings on one facade"
    # A rectangular footprint is convex, so containment of its four vertices
    # guarantees that the complete quad stays inside the rasterised envelope.
    x, y, w, h, yaw = np.array([b[1:6] for b in rows])[indices].transpose(2, 0, 1)
    c, s = np.cos(np.deg2rad(yaw)), np.sin(np.deg2rad(yaw))
    dx, dy = p[:, :, 0] / 100 - ny_plan.ORIGIN[0] - x, p[:, :, 1] / 100 - ny_plan.ORIGIN[1] - y
    assert (abs(dx * c + dy * s) <= w / 2 + PAD).all() and (abs(dy * c - dx * s) <= h / 2 + PAD).all()
    return len(walls)


def main():
    import numpy as np
    from PIL import Image

    rows = buildings()
    layers = assign(rows)
    owners = raster(rows)
    walls = verify_static(rows, owners)
    farm = [i for r, i in zip(rows, layers) if farm_neighbourhood(r.lot)]
    assert set(farm) == set(layers) == set(range(LAYERS))
    # -1 is the unused background. It never intersects a finished wall.
    pixels = np.array(layers + [0], np.uint8)[owners] * STEP
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray(pixels).save(OUTPUT)
    with Image.open(OUTPUT) as image:
        assert image.mode == "L" and np.array_equal(image, pixels)
    # Keep the individual entries compact and diffable. A lot can have as
    # many as three homes so include each anchor in city-plan metres.
    entries = [[*b.lot, round(b.x, 3), round(b.y, 3), b.kind, layer] for b, layer in zip(rows, layers)]
    summary = dict(
        seed=SEED,
        buildings=len(rows),
        quads=walls,
        city=np.bincount(layers).tolist(),
        farm=np.bincount(farm).tolist(),
        columns=["lot_i", "lot_j", "x_m", "y_m", "kind", "layer"],
    )
    text = json.dumps(summary, indent=2).removesuffix("\n}")
    table = ",\n    ".join(map(json.dumps, entries))
    OUTPUT.with_suffix(".json").write_text(
        text + ',\n  "assignments": [\n    ' + table + "\n  ]\n}\n", encoding="utf8"
    )
    print(
        f"WALL_LAYOUT_PASS {len(rows)} buildings, {walls} static quads",
        "city",
        np.bincount(layers),
        "farm",
        np.bincount(farm),
    )


if __name__ == "__main__":
    main()
