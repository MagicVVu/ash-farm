"""Warehouse fixtures in centimetres. Front is -Y; the finished floor is Z=0."""

import math

import concourse
import dispatch_art
import dock_art
import vault_art


def _frame_table(s, group, x, y, width, depth, height, top="zinc"):
    """Tubular bench with inset legs, footplates and a clear knee space."""
    dx, dy = width / 2 - 7, depth / 2 - 7
    for px in (x - dx, x + dx):
        for py in (y - dy, y + dy):
            s.box(group, "dark", (px, py, 1.5), (11, 11, 3), bevel=0.6)
            s.box(group, "painted", (px, py, height / 2), (5, 5, height - 3))
        s.box(group, "steel", (px, y, 22), (4, dy * 2, 4))
    for py in (y - dy, y + dy):
        s.box(group, "painted", (x, py, height - 8), (width - 9, 5, 11), bevel=0.6)
    s.box(group, "steel", (x, y + dy, 22), (width - 9, 4, 4))
    s.box(group, top, (x, y, height - 2), (width, depth, 4), bevel=1.1)
    s.collider(group, (x, y, height / 2), (width, depth, height))


def _stacked_rings(s, group, material, rings):
    """Connect ordered polygon cross-sections, cap both ends with outward winding."""
    sides = len(rings[0])
    verts = [point for ring in rings for point in ring]
    faces = [tuple(reversed(range(sides)))]
    for row in range(len(rings) - 1):
        low, high = row * sides, (row + 1) * sides
        for i in range(sides):
            j = (i + 1) % sides
            faces.append((low + i, low + j, high + j, high + i))
    top = (len(rings) - 1) * sides
    faces.append(tuple(top + i for i in range(sides)))
    s.prism(group, material, verts, faces)


def _oval(s, group, material, x, y, z, profile, sides=8):
    rings = []
    for dz, radius_x, radius_y, offset_x in profile:
        rings.append([(x + offset_x + radius_x * math.cos(i * math.tau / sides),
                       y + radius_y * math.sin(i * math.tau / sides), z + dz)
                      for i in range(sides)])
    _stacked_rings(s, group, material, rings)


def _terminal(s):
    # Beside the human door. Its entire swept area and the passage to the central aisle stay open.
    x, y = -484, -317
    group = "RegistrationCounter"
    _frame_table(s, group, x, y, 165, 85, 92, top="wood")
    s.box(group, "painted", (x, y + 33, 53), (150, 5, 51), bevel=1)
    for px in (x - 72, x + 72):
        s.box(group, "zinc", (px, y - 31, 69), (4, 8, 26), bevel=0.7)
    s.box(group, "orange", (x, y - 41, 86), (154, 6, 3))
    s.box(group, "dark", (x, y + 15, 95), (66, 29, 6), bevel=1)
    s.box(group, "steel", (x, y + 20, 108), (20, 14, 27), bevel=1)
    s.box(group, "painted", (x, y + 17, 148), (156, 24, 87), bevel=3)
    s.box(group, "dark", (x, y + 3, 148), (146, 5, 78), bevel=1.7)
    s.box(group, "ink", (x, y - 0.5, 148), (139, 2, 71), bevel=0.9)
    for px in (x - 74, x + 74):
        for pz in (111, 185):
            s.cyl(group, "zinc", (px, y + 2, pz), (px, y, pz), 1.25, sides=6)
    for i in range(5):
        s.box(group, "dark", (x + 53 + i * 3.4, y + 15, 192), (1.2, 12, 1))
    # A bolted station identifier, a caged pilot light and a reinforced bezel.
    # Keep the world-space inventory widget entirely inside the opening.
    s.box(group, "dark", (x - 23, y + 10, 197), (100, 8, 12), bevel=1.4)
    s.box(group, "orange", (x - 64, y + 5.5, 197), (13, 1.4, 9))
    s.text(group, "ink", "04", (x - 64, y + 4.5, 197), 5)
    s.text(group, "white", "GREYLINE  /  STOCK", (x - 16, y + 5.7, 197), 5.3)
    for px in (x - 75.5, x + 75.5):
        s.box(group, "rubber", (px,y + 4,148), (5,9,54), bevel=1)
        for z in (126,133,140,147,154,161,168):
            s.box(group, "steel", (px,y - .7,z), (4,1.2,2))
    s.box(group, "rubber", (x + 58, y + 3, 107), (23, 6, 4.5), bevel=.8)
    for i, coat in enumerate(("dark","yellow","cyan")):
        s.box(group, coat, (x + 51 + i*7, y - .4, 107), (5,1.5,1.8))
    # Serial plate and replaceable fuse drawer at knee height.
    s.box(group, "dark", (x - 30, y - 40, 78), (70,4,12), bevel=.7)
    s.text(group,"white","AF-04    24 V    DC",(x - 30,y - 42.4,78),5)
    for px in (x - 61, x + 1):
        s.cyl(group,"zinc",(px,y-42,78),(px,y-43,78),1.4,6)

    # Separate, tactile keyboard and guarded acknowledge button on the leading edge.
    s.box(group, "dark", (x - 10, y - 24, 94.5), (88, 29, 5), bevel=1.3)
    for row in range(3):
        for col in range(11):
            s.box(group, "zinc" if col < 9 else "painted",
                  (x - 45 + col * 6.4 + row * 0.6, y - 30 + row * 6, 98),
                  (5.1, 4.3, 2), bevel=0.4)
    s.box(group, "painted", (x - 12, y - 36, 98), (36, 3.5, 2), bevel=0.4)
    s.box(group, "steel", (x + 57, y - 23, 95), (26, 22, 6), bevel=1)
    s.cyl(group, "orange", (x + 57, y - 23, 98), (x + 57, y - 23, 101), 5, sides=12)
    for px in (x + 48, x + 66):
        s.box(group, "zinc", (px, y - 23, 100), (2, 18, 6), bevel=0.5)
    s.collider(group, (x, y + 17, 143), (156, 25, 98))
    s.marker("Terminal", (x, y - 100, 111))
    s.marker("Access", (x, y - 100, 99))
    # Front of the glass is y - 1.5. Leave a full 134 x 66 cm writing area.
    s.marker("Screen", (x - 66, y - 3, 181))
    s.marker("ScreenRight", (x + 66, y - 3, 181))
    s.marker("ScreenBottom", (x - 66, y - 3, 115))

    group = "DispatchFiles"
    x, y = -830, -242
    _frame_table(s, group, x, y, 81, 128, 82, top="wood")
    for i in range(3):
        py = y - 36 + 33 * i
        s.box(group, "painted", (x, py, 83.75), (56, 27, 3.5), bevel=0.7)
        for px in (x - 27, x + 27):
            s.box(group, "steel", (px, py, 88), (2.5, 27, 10))
        s.box(group, "steel", (x, py + 13, 90), (55, 2, 13))
        s.box(group, "white", (x - 2, py - 1, 86.4), (43, 21, 2), rot=(0, 0, -3 + i * 2))
        s.box(group, "orange", (x + 14, py - 3, 87.8), (5, 13, 0.8))


def _sorting_station(s):
    x, y = -33, -427
    group = "SortingBench"
    _frame_table(s, group, x, y, 226, 96, 92)
    s.box(group, "zinc", (x, y - 46, 101), (222, 3, 20), bevel=1)
    for px in (x - 110, x + 110):
        s.box(group, "zinc", (px, y - 2, 95.5), (3, 90, 7), bevel=0.6)
    # Draining and grading section. The slats end at a recessed collection bin.
    s.box(group, "dark", (x - 49, y - 3, 93), (97, 63, 2), bevel=0.7)
    for i in range(12):
        s.cyl(group, "zinc", (x - 91 + i * 7.5, y - 32, 95),
              (x - 91 + i * 7.5, y + 26, 95), 1.5, sides=6)
    s.box(group, "painted", (x - 55, y + 13, 59), (77, 53, 32), bevel=1.4)
    # Under-counter drawer hangs from two runners, not from the front handle.
    for px in (x-88,x-22):
        s.box(group,"steel",(px,y+11,81.5),(6,56,13))
    s.box(group, "dark", (x - 55, y + 40, 61), (29, 2, 6), bevel=0.7)
    s.box(group, "orange", (x - 55, y + 40, 51), (18, 1.5, 3))

    # Two empty destinations for the graded produce, with rails for removable batch cards.
    for px, tag, label in ((x + 29, "leaf", "SORTED"), (x + 79, "orange", "HOLD")):
        s.box(group, "rubber", (px, y - 2, 93), (44, 57, 2), bevel=1)
        for side in (-1, 1):
            s.box(group, "zinc", (px + side * 21, y - 2, 99), (2, 56, 13), bevel=0.5)
        s.box(group, "zinc", (px, y - 29, 99), (43, 2, 13))
        s.box(group, "painted", (px, y + 24, 97), (43, 3, 9))
        s.box(group, tag, (px, y + 26, 97), (34, 1.5, 6.5))
        s.text(group, "white", label, (px, y + 27.2, 97), 3.5, face="back")
    s.marker("Sorting", (x + 42, y + 103, 106))


def _receiving(s):
    x, y = 810, -361
    group = "DockReadout"
    s.box(group, "dark", (x, y, 3), (63, 55, 6), bevel=1.2)
    s.box(group, "painted", (x, y + 3, 71), (16, 18, 135), bevel=1.2)
    for px in (x - 24, x + 24):
        for py in (y - 19, y + 19):
            s.cyl(group, "zinc", (px, py, 5), (px, py, 8), 2.5, sides=6)
    s.beam(group, "zinc", (x - 3, y + 2, 101), (x - 26, y - 5, 119), 4)
    s.box(group, "painted", (x, y, 149), (67, 25, 69), bevel=2)
    s.box(group, "ink", (x, y - 13.6, 155), (55, 3, 43), bevel=1.3)
    s.cyl(group, "white", (x - 10, y - 15, 155), (x - 10, y - 17, 155), 16.5, sides=24)
    for i in range(7):
        angle = math.radians(18 + i * 24)
        dx, dz = math.cos(angle), math.sin(angle)
        s.beam(group, "ink", (x - 10 + 12 * dx, y - 17.5, 155 + 12 * dz),
               (x - 10 + 15 * dx, y - 17.5, 155 + 15 * dz), 1.1)
    s.beam(group, "orange", (x - 10, y - 18.5, 155), (x - 17, y - 18.5, 164), 1.7)
    s.cyl(group, "ink", (x - 10, y - 17, 155), (x - 10, y - 19.5, 155), 2, sides=8)
    for i, material in enumerate(("cyan", "yellow", "dark")):
        s.cyl(group, material, (x + 16, y - 15, 166 - i * 10),
              (x + 16, y - 18, 166 - i * 10), 2.8, sides=8)
    s.text(group, "white", "kg", (x + 14, y - 15.6, 134), 5)
    s.cyl(group, "rubber", (x + 12, y + 9, 7), (x + 12, y + 9, 124), 2.6, sides=8)
    s.collider(group, (x, y, 93), (67, 55, 186))
    s.marker("Weighing", (x - 13, y - 75, 128))

    # A dock jack stays parked beside the partition; the 360 cm rolling door stays clear.
    group = "PalletJack"
    x, y = 355, -469
    for px in (x - 17, x + 17):
        s.box(group, "orange", (px, y - 51, 10), (15, 103, 7), bevel=2)
        s.cyl(group, "rubber", (px - 6, y - 88, 6), (px + 6, y - 88, 6), 5.5, sides=10)
    s.box(group, "orange", (x, y - 1, 20), (51, 22, 24), bevel=2)
    s.cyl(group, "rubber", (x - 9, y + 8, 11), (x + 9, y + 8, 11), 11, sides=12)
    s.cyl(group, "steel", (x, y + 3, 18), (x, y + 20, 87), 4.3, sides=8)
    for px in (x - 14, x + 14):
        s.beam(group, "rubber", (x, y + 19, 84), (px, y + 24, 98), 4)
        s.beam(group, "rubber", (px, y + 24, 98), (px, y + 26, 108), 4)
    s.beam(group, "rubber", (x - 14, y + 26, 108), (x + 14, y + 26, 108), 4.5)
    s.collider(group, (x, y - 38, 14), (55, 137, 28))


def _leaf(s, group, start, end, width):
    """Folded leaf with a ridge down the centre and a closed underside."""
    x, y, z = start
    dx, dy, dz = (end[i] - start[i] for i in range(3))
    horizontal = max(0.01, math.hypot(dx, dy))
    nx, ny = -dy / horizontal, dx / horizontal
    mid = (x + dx * 0.52, y + dy * 0.52, z + dz * 0.52)
    right = (mid[0] - nx * width, mid[1] - ny * width, mid[2])
    left = (mid[0] + nx * width, mid[1] + ny * width, mid[2])
    ridge = (mid[0], mid[1], mid[2] + width * 0.55)
    keel = (mid[0], mid[1], mid[2] - max(0.5, width * 0.15))
    verts = [start, right, end, left, ridge, keel]
    faces = [(i, (i + 1) % 4, 4) for i in range(4)]
    faces += [((i + 1) % 4, i, 5) for i in range(4)]
    s.prism(group, "leaf", verts, faces)


def _seed_sack(s, group, resource, x, y, z):
    # A stitched sack, neck cinched by a tie, with a crop-specific illustrated tag.
    _oval(s, group, "canvas", x, y, z,
          [(0, 16, 12, 0), (6, 21, 15, 0), (32, 19, 13, 1),
           (42, 8, 6, -1), (47, 4, 3.5, -2), (53, 9, 5, -2)], 8)
    _oval(s, group, "wood", x, y, z,
          [(45, 5.5, 4.4, -2), (48, 5.5, 4.4, -2)], 8)
    s.beam(group, "wood", (x - 3, y - 4, z + 47), (x - 10, y - 8, z + 38), 1.6)
    s.box(group, "white", (x, y - 14, z + 22), (20, 2.4, 19), bevel=0.8)
    if resource == "Seed_Carrot":
        s.beam(group, "carrot", (x - 3, y - 16, z + 17), (x + 2, y - 16, z + 24), 3.5)
        s.beam(group, "leaf", (x + 2, y - 16.4, z + 24), (x + 5, y - 16.4, z + 28), 2)
    else:
        s.cyl(group, "leaf", (x, y - 15, z + 22), (x, y - 17, z + 22), 5.7, sides=7)
        s.beam(group, "canvas", (x - 3, y - 17.5, z + 20), (x + 2, y - 17.5, z + 25), 1)
    s.pivot(group, (x, y, z))


def _seed_room(s):
    for x, resource, bank, label in ((-722, "Seed_Carrot", "Carrot", "CARROT"),
                                      (-475, "Seed_Cabbage", "Cabbage", "CABBAGE")):
        y = 533
        group = bank + "SeedCabinet"
        width, depth = 211, 83
        s.box(group, "dark", (x, y, 5), (width - 12, depth - 8, 10), bevel=0.9)
        # Hollow carcass. The former solid block filled the open drawer and
        # obscured its runners. Keep the outside footprint and drawer pivots.
        for side in (-1,1):
            s.box(group,"painted",(x+side*103,y,54),(5,depth,89),bevel=.7)
        s.box(group,"dark",(x,y+39,54),(201,5,89))
        for pz in (12,39.5,66.5,95):
            s.box(group,"steel",(x,y+1,pz),(201,81,1.8))
        # Seed display above the drawer banks remains visibly empty when stock is zero.
        for px in (x - 103, x + 103):
            s.box(group, "painted", (px, y, 142), (5, depth, 89))
        s.box(group, "dark", (x, y + 39, 142), (204, 4, 89))
        for h in (100, 185):
            s.box(group, "zinc", (x, y, h), (212, depth + 1, 4), bevel=0.7)
        s.box(group, "painted", (x, y - 39, 181), (208, 6, 12))
        s.text(group, "white", label, (x, y - 42.6, 181), 6)
        s.collider(group, (x, y, 93), (width, depth, 186))
        for i in range(3):
            pz = 26 + 27 * i
            # One upper drawer is cracked open; its wall, base and runner remain visible.
            py = y - (13 if i == 2 and bank == "Carrot" else 0)
            drawer = bank + "SeedDrawer" + ("Low", "Mid", "Top")[i]
            s.box(drawer, "dark", (x, py - 13, pz - 10), (190, 56, 2))
            s.box(drawer, "zinc", (x, py + 14, pz - 4), (189,2,13))
            for px in (x - 95, x + 95):
                s.box(drawer, "zinc", (px, py - 13, pz - 4), (2, 56, 13))
                s.box(group, "steel", (x+(px-x)*98/95, y - 7, pz - 2), (5,64,4))
            s.box(drawer, "zinc", (x, py - 43, pz), (201, 5, 25), bevel=0.9)
            s.box(drawer, "dark", (x - 54, py - 46.5, pz), (27, 2.5, 7), bevel=0.5)
            s.box(drawer, "white", (x - 54, py - 48, pz), (21, 1, 4.5))
            for px in (x - 13, x + 13):
                s.cyl(drawer, "steel", (px, py - 45, pz), (px, py - 52, pz), 1.8, sides=8)
            s.cyl(drawer, "steel", (x - 13, py - 52, pz), (x + 13, py - 52, pz), 2.1, sides=8)
            s.pivot(drawer, (x, py, pz))
        for level in range(1, 4):
            px = x + (level - 2) * 58
            _seed_sack(s, f"Stock_{resource}_{level}", resource, px, y - 4, 102)


def _seed_sampling(s):
    x, y = -489, 284
    group = "SeedSamplingBench"
    _frame_table(s, group, x, y, 193, 83, 89, top="zinc")
    s.box(group, "painted", (x, y - 41, 78), (180, 3, 16), bevel=0.8)
    s.text(group, "white", "SEED ASSAY", (x + 42, y - 43.4, 78), 6)
    s.box(group, "rubber", (x - 42, y, 90.5), (87, 54, 3), bevel=1.4)

    # Equal-arm balance. The pointer reads a fixed scale while the pans hang from the beam.
    bx, by = x - 43, y + 1
    s.box(group, "painted", (bx, by, 95), (47, 31, 7), bevel=1.5)
    s.cyl(group, "steel", (bx, by, 98), (bx, by, 138), 3.6, sides=10)
    s.box(group, "white", (bx, by + 4, 138), (20, 3, 13), bevel=0.8)
    for i in range(-3, 4):
        s.box(group, "ink", (bx + i * 2.3, by + 2.1, 141), (0.7, 1.1, 3 if i else 5))
    s.beam(group, "steel", (bx, by, 136), (bx - 2, by, 142), 1.2)
    s.beam(group, "zinc", (bx - 32, by, 131), (bx + 32, by, 131), 2.8)
    for px in (bx - 32, bx + 32):
        s.cyl(group, "dark", (px, by, 131), (px, by, 127), 1.4, sides=7)
        for a in (0, 2 * math.pi / 3, 4 * math.pi / 3):
            s.cyl(group, "zinc", (px, by, 127),
                  (px + 12 * math.cos(a), by + 12 * math.sin(a), 107), 0.5, sides=6)
        _oval(s, group, "zinc", px, by, 102, [(0, 5, 5, 0), (4, 12, 12, 0), (5, 13, 13, 0)], 12)

    # Shallow sample drawers with compartments, numbered specimen vials and a paper lot tag.
    tx, ty = x + 43, y - 6
    s.box(group, "wood", (tx, ty, 91), (67, 42, 4), bevel=1)
    for px in (tx - 32, tx - 10.5, tx + 10.5, tx + 32):
        s.box(group, "wood", (px, ty, 95), (2, 41, 8))
    for py in (ty - 20, ty, ty + 20):
        s.box(group, "wood", (tx, py, 95), (65, 2, 8))
    for i, (px, py) in enumerate(((-21, -10), (0, -10), (21, -10), (-21, 10), (0, 10))):
        vx, vy = tx + px, ty + py
        s.cyl(group, "glass", (vx, vy, 93), (vx, vy, 110), 4.2, sides=10)
        s.cyl(group, "canvas", (vx, vy, 94), (vx, vy, 100 + i % 3), 3.2, sides=8)
        s.cyl(group, "leaf" if i % 2 else "orange", (vx, vy, 110), (vx, vy, 113), 4.7, sides=10)
        s.cyl(group, "white", (vx, vy, 102), (vx, vy, 106), 4.3, sides=10)
    s.box(group, "white", (tx + 10, ty - 21.7, 95), (24, 1.3, 6))
    s.text(group, "ink", "LOT B", (tx + 10, ty - 22.6, 95), 3.5)
    # Wall of the freestanding seed station: labels attach to a narrow specimen shelf.
    for px in (x - 86, x + 86):
        s.box(group, "painted", (px, y + 37, 117), (3, 4, 56))
    s.box(group, "steel", (x, y + 36, 142), (176, 5, 8), bevel=0.5)
    for px, tag, label in ((x + 10, "carrot", "CARROT"), (x + 60, "leaf", "CABBAGE")):
        s.box(group, "white", (px, y + 32.5, 138), (41, 3, 12), bevel=0.6)
        s.box(group, tag, (px - 16, y + 30.5, 138), (3, 1, 9))
        s.text(group, "ink", label, (px + 2, y + 30.5, 138), 4.2)
    s.marker("Sample", (x + 14, y - 98, 103))


def _water_can(s, group, x, y, z):
    # A blue jerrycan with a genuinely open handle and a separate filler neck.
    _oval(s, group, "blue", x, y, z,
          [(0, 15, 11, 0), (3, 18, 13, 0), (38, 18, 13, 0),
           (47, 14, 9, -2)], 8)
    for px in (x - 10, x + 1):
        s.box(group, "blue", (px, y, z + 51), (4, 6, 11), bevel=1.1)
    s.box(group, "blue", (x - 4.5, y, z + 58), (15, 6, 5), bevel=1.1)
    s.cyl(group, "dark", (x + 10, y, z + 45), (x + 10, y, z + 50), 4.5, sides=10)
    for sign in (-1, 1):
        s.beam(group, "blue", (x - 10, y - 12, z + 24 - sign * 9),
               (x + 10, y - 12, z + 24 + sign * 9), 2.7)
    s.box(group, "white", (x, y - 13.1, z + 36), (15, 1.3, 5.2), bevel=0.3)
    s.pivot(group, (x, y, z))


def _timber_bundle(s, group, x, y, z):
    # End grain faces the aisle; the two bands bind all four timbers into a single display unit.
    for layer in range(2):
        for side in (-1, 1):
            length = 63 + side * 3 - layer
            px, pz = x + side * 9.0, z + 6.5 + layer * 13
            s.box(group, "wood", (px, y, pz), (16.5, length, 12.5), bevel=0.8)
            s.box(group, "rust", (px - side * 3, y - length / 2 - 0.4, pz),
                  (1.1, 0.7, 8), rot=(0, side * 13, 0))
    for py in (y - 18, y + 19):
        s.box(group, "zinc", (x, py, z + 26.8), (36, 4, 1.8))
        for side in (-1, 1):
            s.box(group, "zinc", (x + side * 17.6, py, z + 13), (1.8, 4, 26))
    s.pivot(group, (x, y, z))


def _produce_tray(s, group, x, y, z, accent):
    s.box(group, "wood", (x, y, z + 1.8), (54, 56, 3.6), bevel=0.7)
    for px in (x - 25, x + 25):
        for py in (y - 26, y + 26):
            s.box(group, "wood", (px, py, z + 8), (4, 4, 15.5))
    for h in (6.5, 12.3):
        for py in (y - 27, y + 27):
            s.box(group, "wood", (x, py, z + h), (53, 2.5, 4.3))
        for px in (x - 26, x + 26):
            s.box(group, "wood", (px, y, z + h), (2.5, 54, 4.3))
    s.box(group, accent, (x - 13, y - 28.8, z + 8), (12, 1.3, 5))


def _carrot(s, group, x, y, z, yaw):
    # Local root grows from its taper to the shoulder along the tray.
    dx, dy = math.sin(yaw), math.cos(yaw)
    rings = []
    for along, radius, height in ((-12, 0.7, 0), (-8, 2, 1), (2, 4.1, 3),
                                   (11, 5.1, 4), (14, 3.6, 5)):
        ring = []
        for i in range(7):
            c = math.cos(math.tau * i / 7)
            v = math.sin(math.tau * i / 7)
            ring.append((x + along * dx - dy * radius * c,
                         y + along * dy + dx * radius * c,
                         z + height + radius * v))
        rings.append(ring)
    _stacked_rings(s, group, "carrot", rings)
    start = (x + 14 * dx, y + 14 * dy, z + 5)
    for spread in (-0.8, 0, 0.8):
        a = yaw + spread
        _leaf(s, group, start, (start[0] + 9 * math.sin(a), start[1] + 9 * math.cos(a),
                                start[2] + 7 - abs(spread)), 2.2)


def _cabbage(s, group, x, y, z, radius, turn):
    r = radius
    _oval(s, group, "leaf", x, y, z,
          [(0, r * 0.6, r * 0.5, 0), (r * 0.43, r, r * 0.93, 0),
           (r, r * 0.78, r * 0.74, 0), (r * 1.23, r * 0.33, r * 0.26, -1)], 8)
    for i in range(5):
        a = turn + math.tau * i / 5
        ca, sa = math.cos(a), math.sin(a)
        root = (x + ca * r * 0.52, y + sa * r * 0.52, z + r * 0.36)
        tip = (x + ca * r * 1.15, y + sa * r * 1.15, z + r * 0.72)
        _leaf(s, group, root, tip, r * 0.32)
        s.beam(group, "canvas", (x + ca * r * 0.24, y + sa * r * 0.24, z + r * 1.22),
               (x + ca * r * 0.70, y + sa * r * 0.70, z + r * 0.98), 0.65)


def _turnover_rack(s):
    group = "TurnoverRack"
    y, half_width, half_depth = 512, 252, 48
    for px in (-half_width, 0, half_width):
        for py in (y - half_depth, y + half_depth):
            s.box(group, "steel", (px, py, 2), (15, 14, 4), bevel=0.6)
            s.box(group, "painted", (px, py, 112), (7, 7, 220))
            for z in (34, 69, 94, 138, 164, 192):
                s.box(group, "dark", (px, py - 4, z), (2, 1.5, 5))
        s.beam(group, "steel", (px, y - half_depth, 27), (px, y + half_depth, 213), 3)
    for z in (22, 111, 207):
        s.box(group, "wood", (0, y, z - 3), (508, 99, 6), bevel=0.5)
        for py in (y - half_depth, y + half_depth):
            s.box(group, "orange", (0, py, z - 8), (510, 6, 11), bevel=0.8)
    for x1, x2 in ((-248, -3), (3, 248)):
        s.beam(group, "zinc", (x1, y + half_depth, 24), (x2, y + half_depth, 204), 3)
        s.beam(group, "zinc", (x2, y + half_depth, 24), (x1, y + half_depth, 204), 3)
    # Category tags remain with the shelf, independently of available inventory.
    for x, z, label in ((-122, 14, "WATER"), (122, 14, "MATERIALS"),
                         (-122, 103, "CARROT"), (122, 103, "CABBAGE")):
        s.box(group, "dark", (x, y - 52, z), (57, 2, 10))
        s.text(group, "white", label, (x, y - 53.5, z), 4.4)
    s.collider(group, (0, y, 110), (515, 104, 220))
    for level in range(1, 4):
        left = -209 + (level - 1) * 80
        right = 49 + (level - 1) * 80
        _water_can(s, f"Stock_Water_{level}", left, y - 7, 22)
        _timber_bundle(s, f"Stock_Materials_{level}", right, y - 4, 22)
        for resource, x in (("Crop_Carrot", left), ("Crop_Cabbage", right)):
            stock = f"Stock_{resource}_{level}"
            _produce_tray(s, stock, x, y - 6, 111, "carrot" if resource == "Crop_Carrot" else "leaf")
            if resource == "Crop_Carrot":
                for i, offset in enumerate((-15, 0, 15)):
                    # Tray bottom is 111 + 3.6 cm. The low point of the root
                    # is 0.97 cm below its axis. Keep all leaves inside the rails.
                    _carrot(s, stock, x + offset, y - 11 + i % 2 * 4, 115.57,
                            math.radians(8 - i * 9 + level))
            else:
                _cabbage(s, stock, x - 10, y - 16, 114.6, 11.5, 0.3 * level)
                _cabbage(s, stock, x + 10, y + 4, 114.6, 11.5, 0.4 + 0.4 * level)
            s.pivot(stock, (x, y - 6, 111))


def _repair_bench(s):
    x, y = 556, 501
    group = "MaintenanceBench"
    _frame_table(s, group, x, y, 228, 89, 92, top="wood")
    for px in (x - 103, x + 103):
        s.box(group, "painted", (px, y + 38, 153), (5, 7, 129))
    s.box(group, "zinc", (x, y + 37, 158), (209, 4, 100), bevel=1)
    # Perforations outside the silhouettes keep the tools legible from a distance.
    for px in range(-90, 91, 20):
        for h in (120, 139, 158, 177, 196):
            s.box(group, "dark", (x + px, y + 34.4, h), (2.3, 1.3, 3))
    s.box(group, "painted", (x, y + 29, 214), (218, 23, 9), bevel=1)
    s.box(group, "warm", (x, y + 20, 209), (171, 8, 1.8), bevel=0.5)
    py = y + 30
    # Split jaws and handles keep these identifiable as tools rather than printed silhouettes.
    for px, length in ((x - 79, 38), (x - 56, 31), (x - 34, 26)):
        h = 181
        s.cyl(group, "steel", (px, py, h - length), (px, py, h - 3), 2, sides=8)
        s.beam(group, "zinc", (px, py, h - 4), (px - 5, py, h + 1), 3.8)
        s.beam(group, "zinc", (px - 5, py, h + 1), (px - 4, py, h + 7), 3.8)
        s.beam(group, "zinc", (px, py, h - 4), (px + 5, py, h + 1), 3.8)
        s.beam(group, "zinc", (px + 5, py, h + 1), (px + 4, py, h + 7), 3.8)
        s.cyl(group, "dark", (px, py + 6, h - 1), (px, py - 2.5, h - 1), 1.3, sides=6)
    for i in range(3):
        px = x - 8 + i * 13
        s.cyl(group, "zinc", (px, py, 138), (px, py, 168), 1.5, sides=6)
        s.cyl(group, "orange" if i == 1 else "rubber", (px, py, 168), (px, py, 183), 3, sides=8)
    s.box(group, "steel", (x+5,py+1,166), (39,9,3))
    s.cyl(group, "dark", (x+50,py+6,166), (x+50,py-3,166), 3, sides=8)
    s.beam(group, "rubber", (x + 40, py, 148), (x + 50, py, 169), 4)
    s.beam(group, "rubber", (x + 59, py, 148), (x + 50, py, 169), 4)
    s.beam(group, "zinc", (x + 47, py, 168), (x + 54, py, 179), 2.5)
    s.beam(group, "zinc", (x + 53, py, 168), (x + 47, py, 179), 2.5)
    s.box(group, "dark", (x + 82, py+.5, 158), (16, 9, 33), bevel=1)
    s.box(group, "glass", (x + 82, py - 3.8, 164), (11, 1.4, 9))
    s.cyl(group, "orange", (x + 82, py - 4, 153), (x + 82, py - 6, 153), 3, sides=8)

    # Bench vice, visible lead screw and sliding T-handle.
    vx, vy = x - 79, y - 19
    s.cyl(group, "painted", (vx, vy, 92), (vx, vy, 99), 14, sides=12)
    s.box(group, "painted", (vx, vy - 2, 105), (28, 29, 15), bevel=1.8)
    for jawy in (vy - 17, vy + 10):
        s.box(group, "painted", (vx, jawy, 115), (35, 7, 14), bevel=1.2)
        s.box(group, "zinc", (vx, jawy, 122), (35, 6, 4), bevel=0.6)
    s.cyl(group, "zinc", (vx, vy - 35, 106), (vx, vy + 7, 106), 3.5, sides=8)
    s.cyl(group, "zinc", (vx - 12, vy - 34, 106), (vx + 12, vy - 34, 106), 1.6, sides=8)
    # Bench-top replacement impeller housing with bolted cover.
    mx, my = x + 61, y - 3
    s.box(group, "steel", (mx, my, 95), (43, 41, 6), bevel=1)
    s.cyl(group, "painted", (mx, my - 13, 113), (mx, my + 13, 113), 17, sides=12)
    s.cyl(group, "zinc", (mx, my - 14, 113), (mx, my - 17, 113), 15, sides=12)
    s.cyl(group, "dark", (mx, my - 17, 113), (mx, my - 20, 113), 6, sides=10)
    for i in range(6):
        a = math.tau * i / 6
        px, pz = mx + 12 * math.cos(a), 113 + 12 * math.sin(a)
        s.cyl(group, "steel", (px, my - 17, pz), (px, my - 19, pz), 1.5, sides=6)
    s.collider(group, (x, y + 35, 153), (218, 22, 123))
    s.marker("Workbench", (x - 16, y - 100, 110))


def _front_ring(s, group, material, x, y, z, radius, tube, sides):
    for i in range(sides):
        a, b = math.tau * i / sides, math.tau * (i + 1) / sides
        s.cyl(group, material, (x + radius * math.cos(a), y, z + radius * math.sin(a)),
              (x + radius * math.cos(b), y, z + radius * math.sin(b)), tube, sides=6)


def _dial(s, group, x, y, z, radius):
    s.cyl(group, "steel", (x, y + 4, z), (x, y - 2, z), radius + 1, sides=16)
    s.cyl(group, "white", (x, y - 2, z), (x, y - 2.8, z), radius, sides=16)
    for i in range(8):
        a = math.radians(-27 + 32 * i)
        dx, dz = math.cos(a), math.sin(a)
        s.beam(group, "orange" if i < 2 else "ink",
               (x + radius * 0.67 * dx, y - 3.2, z + radius * 0.67 * dz),
               (x + radius * 0.9 * dx, y - 3.2, z + radius * 0.9 * dz), 0.8)
    s.beam(group, "ink", (x, y - 3.6, z), (x - radius * 0.46, y - 3.6, z + radius * 0.56), 1.2)


def _compressor(s):
    group = "CompressorSkid"
    x, y = 529, 259
    s.box(group, "dark", (x, y, 5), (181, 97, 10), bevel=1.5)
    for xx in (x - 50, x + 47):
        for yy in (y - 20, y + 20):
            s.box(group, "painted", (xx, yy, 17), (14, 13, 22), bevel=1)
    # Welded horizontal receiver with domed ends and bands, grounded in four saddles.
    tank_z = 52
    rings = []
    for off, r in ((-84, 6), (-80, 16), (-73, 25), (-62, 31), (62, 31),
                   (73, 25), (80, 16), (84, 6)):
        rings.append([(x + off, y + r * math.cos(math.tau*i/16), tank_z + r * math.sin(math.tau*i/16))
                      for i in range(16)])
    _stacked_rings(s, group, "blue", rings)
    for off in (-53, 51):
        s.cyl(group, "zinc", (x + off, y, tank_z), (x + off + 3, y, tank_z), 31.6, sides=16)
    s.box(group, "white", (x - 24, y - 30.9, tank_z), (43, 1.7, 14), bevel=0.8)
    s.text(group, "ink", "AIR 08", (x - 24, y - 32.0, tank_z), 6.1)
    s.box(group, "steel", (x, y, 84), (111, 46, 6), bevel=1)

    # Electric motor with cooling fins, shaft coupling and a finned compressor head.
    s.cyl(group, "painted", (x - 49, y, 105), (x + 6, y, 105), 17, sides=12)
    for off in (-42, -34, -26, -18, -10, -2):
        s.cyl(group, "steel", (x + off, y, 105), (x + off + 2, y, 105), 19.5, sides=12)
    s.box(group, "painted", (x - 21, y, 126), (24, 17, 10), bevel=1.3)
    s.cyl(group, "zinc", (x + 6, y, 105), (x + 23, y, 105), 6, sides=10)
    s.box(group, "orange", (x + 15, y - 6, 110), (18, 28, 19), bevel=2.5)
    s.box(group, "painted", (x + 39, y, 101), (34, 38, 27), bevel=2)
    for yy in (y - 9, y + 9):
        s.box(group, "dark", (x+39,yy,121), (23,10,15))
        for h in (115, 120, 125, 130):
            s.box(group, "zinc", (x + 39, yy, h), (30, 14, 3), bevel=0.7)
    # High-pressure regulator, dial and manual isolation wheel.
    s.cyl(group, "zinc", (x + 64, y - 13, 68), (x + 64, y - 13, 121), 3.2, sides=10)
    s.cyl(group, "steel", (x + 64, y - 13, 108), (x + 64, y - 31, 108), 4.6, sides=8)
    _dial(s, group, x + 64, y - 33, 108, 9)
    s.cyl(group, "steel", (x + 64, y - 13, 81), (x + 64, y - 30, 81), 2.6, sides=8)
    _front_ring(s, group, "orange", x + 64, y - 31, 81, 8, 1.4, 10)
    for i in range(3):
        a = math.tau * i / 3
        s.beam(group, "orange", (x + 64, y - 31, 81),
               (x + 64 + 8*math.cos(a), y - 31, 81 + 8*math.sin(a)), 1.6)
    s.collider(group, (x, y, 67), (181, 97, 134))


def _filter_hatch(s, x, y, z):
    group = "FilterHatch"
    angle = -32
    c, sn = math.cos(math.radians(angle)), math.sin(math.radians(angle))

    def pos(u, v, h):
        return x + u*c - v*sn, y + u*sn + v*c, z + h

    def panel(material, u, v, h, size):
        s.box(group, material, pos(u, v, h), size, bevel=0.8, rot=(0, 0, angle))

    # An open, metal-framed inspection window reveals the cartridge even with this cover closed.
    width = 79
    for u in (3, width - 3):
        panel("painted", u, 0, 0, (6, 5, 87))
    for h in (-40, 40):
        panel("painted", width/2, 0, h, (width - 6, 5, 7))
    panel("glass", width/2, 0, 0, (width - 11, 1.4, 74))
    for h in (-28, 28):
        s.cyl(group, "zinc", (x, y, z+h-4), (x, y, z+h+4), 2.4, sides=8)
        s.cyl("FilterBlower", "dark", (x, y, z+h+4), (x, y, z+h+9), 2.6, sides=8)
    for h in (-23, 22):
        panel("steel", width - 3, -4, h, (8, 4, 11))
        panel("orange", width - 3, -7, h - 2, (3.8, 4, 13))
    # Moving mesh and hinge marker share one axis. Three narrow hulls follow the swung leaf.
    for i in range(3):
        s.collider(group, pos(width*(i+0.5)/3, 0, 0), (width*c/3 + 4, width*abs(sn)/3 + 4, 87))
    s.pivot(group, (x, y, z))


def _filtration(s):
    group = "FilterBlower"
    x, y = 743, 270
    s.box(group, "steel", (x, y, 5), (205, 109, 10), bevel=1.4)
    for xx in (x - 87, x + 86):
        for yy in (y - 41, y + 41):
            s.box(group, "painted", (xx, yy, 36), (8, 8, 60))
    s.box(group, "painted", (x, y, 117), (192, 93, 114), bevel=1.8)
    s.box(group, "steel", (x, y, 175), (197, 97, 5), bevel=1)
    s.collider(group, (x, y, 89), (205, 109, 178))
    fy = y - 47

    # Pleated insert can be inspected behind the glazed swinging service cover.
    px = x - 49
    s.box(group, "dark", (px, fy - 1, 119), (82, 4, 84), bevel=0.6)
    for i in range(13):
        s.box(group, "canvas", (px - 32 + 5.3*i, fy - 4, 118),
              (3.6, 5, 70), rot=(0, 0, 19))
    for h in (80, 157):
        s.box(group, "zinc", (px, fy - 5, h), (80, 6, 4), bevel=0.6)
    _filter_hatch(s, px - 39, fy - 8, 119)

    # Actual fan blades, spaced from a radial guard and three separate wire rings.
    fx, fz = x + 48, 121
    s.cyl(group, "dark", (fx, fy+1, fz), (fx, fy - 4, fz), 39, sides=20)
    for i in range(7):
        a = math.tau * i / 7
        points = [(fx + r*math.cos(a+da), fz + r*math.sin(a+da))
                  for r, da in ((7, 0), (14, -0.15), (35, 0.04), (32, 0.45), (15, 0.3))]
        front = [(xx, fy - 8, zz) for xx, zz in points]
        back = [(xx, fy - 5, zz) for xx, zz in points]
        count = len(points)
        faces = [tuple(range(count)), tuple(reversed(range(count, count*2)))]
        faces.extend((i, count+i, count+(i+1)%count, (i+1)%count) for i in range(count))
        s.prism(group, "orange", front + back, faces)
    s.cyl(group, "steel", (fx, fy - 4, fz), (fx, fy - 11, fz), 8, sides=12)
    for dx in (-37,37):
        s.cyl(group, "dark", (fx+dx,fy-3,fz),(fx+dx,fy-13,fz),2.4,8)
    for r in (13, 25, 38):
        _front_ring(s, group, "zinc", fx, fy - 13, fz, r, 1 if r < 38 else 2.2, 16)
    for i in range(4):
        a = math.pi * (i + 0.5)/4
        dx, dz = 38*math.cos(a), 38*math.sin(a)
        s.beam(group, "steel", (fx - dx, fy - 12, fz - dz), (fx + dx, fy - 12, fz + dz), 1.8)
    s.marker("Repair", (fx, fy - 85, 120))

    # Large conditioned-air duct reaches the existing rear-wall grille at (782, 580, 260).
    dx, top = 782, 260
    s.box(group, "zinc", (dx, y + 17, 218), (66, 61, 87), bevel=2)
    s.box(group, "zinc", (dx, (y + 17 + 581)/2, top), (66, 581-(y+17), 49), bevel=2)
    for yy in (y + 47, 391, 488, 573):
        s.box(group, "steel", (dx, yy, top), (70, 5, 53), bevel=1)
    s.box(group, "steel", (dx, 578, top), (86, 4, 65), bevel=1)
    for xx in (dx - 39, dx + 39):
        for zz in (top - 28, top + 28):
            s.cyl(group, "zinc", (xx, 576, zz), (xx, 574, zz), 2.6, sides=6)
    # Compressed air runs to the cartridge back-pulse manifold on its side.
    s.cyl(group, "rust", (593, 246, 121), (643, 246, 121), 3.1, sides=10)
    s.cyl(group, "steel", (638, 246, 121), (651, 246, 121), 5.5, sides=8)
    s.collider(group, (dx, (y + 17 + 581)/2, top), (70, 581-(y+17), 53))


def _service_locker(s):
    x, y = 820, 382
    group = "ServiceLocker"
    s.box(group, "dark", (x, y, 5), (82, 68, 10), bevel=0.8)
    s.box(group, "painted", (x, y, 90), (89, 69, 165), bevel=1.7)
    s.box(group, "ink", (x, y - 35, 101), (80, 2, 127), bevel=1)
    s.box(group, "yellow", (x, y - 35.5, 26), (61, 2, 2.5))
    s.collider(group, (x, y, 86), (90, 70, 172))
    panel = "ServiceLockerDoor"
    front = y - 37
    s.box(panel, "painted", (x, front, 101), (78, 4, 125), bevel=1.1)
    for h in (61, 69, 77, 85):
        s.box(panel, "ink", (x, front - 2.3, h), (52, 1.8, 4))
        s.box(panel, "zinc", (x, front - 3.3, h + 1.6), (53, 3.5, 1.5))
    s.box(panel, "white", (x - 13, front - 3, 132), (30, 2, 19), bevel=0.6)
    s.box(panel, "ink", (x - 13, front - 4.3, 135), (20, 1, 2))
    s.box(panel, "orange", (x - 13, front - 4.3, 129), (14, 1, 2))
    s.cyl(panel, "steel", (x + 26, front - 2, 108), (x + 26, front - 9, 108), 3.5, sides=8)
    s.box(panel, "rubber", (x + 26, front - 8.5, 103), (5, 4, 15), bevel=1)
    # Pin centres define the actual hinge, not the geometric centre of the door.
    hinge_x = x - 38
    for h in (62, 139):
        s.cyl(group, "dark", (hinge_x, front - 2, h - 6), (hinge_x, front - 2, h - 1), 2.2, sides=8)
        s.cyl(panel, "zinc", (hinge_x, front - 2, h - 1), (hinge_x, front - 2, h + 6), 2.2, sides=8)
    s.pivot(panel, (hinge_x, front - 2, 101))


def _task_light(s, group, marker, x, y, z, mount_y, mount_z, light_mat):
    # Cantilevers rest on the counter or cabinet. The light stays mounted even when the roof is lifted.
    for px in (x - 55, x + 55):
        s.box(group, "zinc", (px, mount_y, mount_z + 1.5), (12, 11, 3), bevel=0.6)
        s.box(group, "painted", (px, mount_y, (z + 23 + mount_z) / 2),
              (4.5, 4.5, z + 23 - mount_z))
        s.box(group, "painted", (px, (mount_y + y) / 2, z + 23), (4.5, mount_y - y + 4.5, 4.5))
        s.cyl(group, "steel", (px, y, z + 4), (px, y, z + 23), 1.8, sides=8)
    s.box(group, "painted", (x, y, z + 4), (131, 22, 7), bevel=1.1)
    for py in (y - 5, y + 5):
        s.cyl(group, light_mat, (x - 58, py, z), (x + 58, py, z), 2.5, sides=8)
        for px in (x - 61, x + 61):
            s.box(group, "steel", (px, py, z + 1), (5, 7, 8), bevel=0.8)
    s.marker(marker, (x, y, z - 4))


def build(s):
    """Furnish the six bays; the -140..100 cross aisle remains unobstructed."""
    _terminal(s)
    _sorting_station(s)
    _receiving(s)
    _seed_room(s)
    _seed_sampling(s)
    _turnover_rack(s)
    _repair_bench(s)
    _service_locker(s)
    _compressor(s)
    _filtration(s)
    _task_light(s, "RegistrationLight", "WarmLight", -484, -307, 237, -281, 92, "warm")
    _task_light(s, "SeedRoomLight", "CoolLight", -599, 466, 237, 515, 187, "cyan")
    dispatch_art.build(s)
    vault_art.build(s)
    dock_art.build(s)
    concourse.build(s)
