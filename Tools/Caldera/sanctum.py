"""Eclipse works. The old purifier was built around a suspended solar dial.

Station axes in centimetres. The rotor is authored around local north at its
own origin and placed by the game. All other geometry belongs to the hall.
"""
from math import cos, sin, tau, radians, hypot
from random import Random
from station_geometry import Station, outward


HALL = "EclipseHall"
WHEEL = "SunWheel"
HUB = (0, 0, 8100)


def solid(s, group, mat, a, b):
    """Closed frustum between matching convex profiles, including mirrored ones."""
    pts = a+b
    n = len(a)
    faces = [list(range(n)), list(range(n, n+n))]
    faces += [[i, (i+1)%n, (i+1)%n+n, i+n] for i in range(n)]
    center = tuple(sum(c)/len(pts) for c in zip(*pts))
    s.prism(group, mat, pts, [outward(pts, f, center) for f in faces])


def plate(s, group, mat, profile, y, d):
    solid(s, group, mat, *[[(x, j, z) for x, z in profile] for j in (y-d/2, y+d/2)])


def shaft(s, mat, x, y, foot, top, r, end, sides=8):
    solid(s, HALL, mat, *[[(x+w*cos(tau*(i+.5)/sides), y+w*sin(tau*(i+.5)/sides), z)
                           for i in range(sides)] for z, w in ((foot, r), (top, end))])


def polar(r, a):
    return r*cos(radians(a)), r*sin(radians(a))


def arc(s, group, mat, center, inner, outer, depth, start=0, sweep=360, count=64, floor=False):
    """Continuous moulding with true end caps. No internal faces at radial joints."""
    x, y, z = center
    verts, faces = [], []
    closed = sweep == 360
    for i in range(count+int(not closed)):
        a = start+sweep*i/count
        for r, t in ((inner, -depth/2), (outer, -depth/2), (outer, depth/2), (inner, depth/2)):
            u, v = polar(r, a)
            verts.append((x+u, y+v, z+t) if floor else (x+u, y-t, z+v))
    for i in range(count):
        a, b = 4*i, (4*i+4)%len(verts)
        faces.extend((a+j, b+j, b+(j+1)%4, a+(j+1)%4) for j in range(4))
    if not closed:
        faces += [(0, 1, 2, 3), tuple(reversed(range(4*count, 4*count+4)))]
    s.prism(group, mat, verts, faces)


def wedge(s, group, mat, points, y, d):
    plate(s, group, mat, [polar(r, a) for r, a in points], y, d)


def astrolabe(s):
    # The central occluder is a black, faceted lens clamped by four brass jaws.
    # Separate thin tracks bridge the gaps between torn collector panels.
    g = WHEEL
    s.pivot(g, HUB)
    rng = Random(504)
    for side in (-1, 1):
        for r0, r1, d0, d1 in ((559, 512, 0, 87), (512, 375, 87, 144), (375, 160, 144, 180)):
            solid(s, g, "eclipse", *[[(x, side*d, z) for x, z in
                                       (polar(r, 360*i/48) for i in range(48))]
                                      for r, d in ((r0, d0), (r1, d1))])
        s.cyl(g, "eclipse", (0, side*173, 0), (0, side*185, 0), 161, 48)
        arc(s, g, "brass", (0, side*187, 0), 65, 91, 22)
        arc(s, g, "fault_cyan", (0, side*192, 0), 38, 51, 10)
    for r, w, d, m in ((556, 31, 83, "fault_warm"), (600, 24, 127, "brass"),
                       (676, 16, 36, "fault_amber"), (790, 74, 181, "dark"),
                       (865, 21, 187, "brass"), (2315, 25, 50, "brass"),
                       (2390, 27, 100, "fault_amber"), (2780, 160, 145, "dark")):
        arc(s, g, m, (0, 0, 0), r, r+w, d, count=128)
    for i in range(24):
        a = i*15
        wedge(s, g, "brass", [(568, a-1.1), (880, a-1.9), (880, a+1.9), (568, a+1.1)], 0, 194)
        if i%2:
            wedge(s, g, "brass", [(880, a-2), (1190, a), (880, a+2)], 0, 65)
        else:
            # Curving blades of an enormous partly open iris.
            for j in range(6):
                r = 854+256*j
                b = a+2.35*j
                wedge(s, g, "brass", [(r, b-1), (r+260, b+1.35), (r+260, b+3.35), (r, b+1)], 0, 84)
            wedge(s, g, "dark", [(1370, a+5), (2340, a+9), (2360, a+15)], 0, 108)
            wedge(s, g, "brass", [(1700, a+8), (2300, a+11), (2300, a+13)], 0, 115)
            x, z = polar(2260, a+13)
            s.cyl(g, "fault_cyan", (x, -69, z), (x, 69, z), 44, 10)
    for i in range(36):
        a = i*10
        damaged = i in {2, 3, 4, 11, 19, 20, 28, 31}
        if not damaged:
            arc(s, g, "rust" if i%5 else "brass", (0, 0, 0), 2480, 2840, 155, a+.3, 9.4, 4)
            arc(s, g, "dark", (0, 0, 0), 2570, 2760, 176, a+.65, 8.7, 4)
            arc(s, g, "fault_warm", (0, 0, 0), 2510, 2538, 170, a+.7, 8.6, 3)
            arc(s, g, "brass", (0, 0, 0), 2880, 2960, 173, a+.25, 9.5, 4)
            for j in range(5):
                t = a+1+2*j
                wedge(s, g, "brass", [(2590, t-.24), (2745 if j==2 else 2685, t-.24),
                                       (2745 if j==2 else 2685, t+.24), (2590, t+.24)], 0, 195)
        # Broken alternating stone teeth preserve just enough of the original sunburst.
        if damaged:
            for j in range(4):
                t, r = a+rng.uniform(1, 8), rng.uniform(3040, 3580)
                wedge(s, g, "ceramic" if j%2 else "brass", [(r-75, t-1), (r+93, t), (r+25, t+1.4)],
                      rng.uniform(-96, 96), 56)
            continue
        wedge(s, g, "basalt", [(2940, a+.8), (3350, a+1), (3250, a+8), (2940, a+9.1)], 0, 126)
        wedge(s, g, "ceramic", [(2960, a+1.3), (3300, a+1.6), (3230, a+5), (2960, a+8)], 0, 146)
        wedge(s, g, "brass", [(2390, a-.66), (2980, a-.89), (3730 if i%3==0 else 3420, a),
                               (2980, a+.89), (2390, a+.66)], 0, 220)
        x, z = polar(2870, a)
        for m, r, d in (("dark", 82, 128), ("brass", 59, 140), ("fault_amber", 38, 149)):
            s.cyl(g, m, (x, -d, z), (x, d, z), r, 12)
    for i in range(12):
        a = i*30
        if i not in (1, 6, 9):
            arc(s, g, "brass", (0, 0, 0), 3440, 3462, 70, a+.7, 28.6, 12)
            arc(s, g, "fault_amber", (0, 0, 0), 3510, 3523, 29, a+1, 25, 12)


def pavement(s):
    # All inlays are flush or very slightly recessed. Solid subfloor under the mosaic.
    s.box(HALL, "basalt", (0, 0, -9), (4190, 1980, 21))
    for r, end, m, n in ((96, 154, "brass", 1), (154, 199, "dark", 1),
                         (199, 224, "fault_amber", 1), (224, 370, "ceramic", 16),
                         (370, 412, "brass", 1), (412, 640, "concrete_dark", 32),
                         (640, 710, "dark", 1), (710, 720, "fault_cyan", 1),
                         (720, 840, "ceramic", 32), (840, 865, "brass", 1),
                         (865, 940, "basalt", 64), (940, 948, "brass", 1)):
        step = 360/n
        for i in range(n):
            gap = 0 if n == 1 else .20
            arc(s, HALL, m, (0, 0, 2.5), r+.6, end-.6, 2.2, i*step+gap/2,
                step-gap, 128//n, floor=True)
    s.cyl(HALL, "dark", (0, 0, 1), (0, 0, 3.7), 95, 64)
    for i in range(64):
        a = i*360/64
        r = 54 if i%4 == 0 else 26
        x, y = polar(651+r/2, a)
        s.box(HALL, "brass", (x, y, 3.6), (r, 8, .8), rot=(0, 0, a))
        if i%4 == 0:
            profile = [(235, a-5), (347, a-10), (621 if i%8==0 else 500, a), (347, a+10)]
            solid(s, HALL, "brass", *[[(x, y, z) for x, y in (polar(*v) for v in profile)] for z in (3, 4)])
    for sign in (-1, 1):
        for j in range(6):
            x = sign*(1047+j*190)
            for k in range(-4, 5):
                s.box(HALL, "concrete_dark" if k%2 else "floor", (x, k*218, 2.5), (187, 215, 2.3))
            for k in (-1, 1):
                s.box(HALL, "brass", (x, k*326, 3), (185, 13, 2))
        for y in (-1, 1):
            for i in range(8):
                a = 11.25*i+.2
                b = a+10.85
                edge = lambda t: min(949/cos(radians(t)), 986/sin(radians(t)))
                points = [polar(r, t) for t, r in ((a, 952), (a, edge(a)), (b, edge(b)), (b, 952))]
                solid(s, HALL, "dark", *[[(sign*u, y*v, z) for u, v in points] for z in (1, 3.3)])


def arch(s, center, half, rise, width, depth, mat, cross=False, cut=0, count=12):
    """Two curved courses terminating at a sharp apex. cut leaves a ruined springer."""
    x, y, z = center
    for sign in (-1, 1):
        def point(i, r):
            t = i/count
            u = sign*(half*(1-t*t)+r*(1-.47*t))
            h = z+rise*(1.16*t-.16*t*t)+r*t
            return (u, h)
        for i in range(count-(cut if sign == 1 else 0)):
            profile = [point(i+.003, 0), point(i+1, 0), point(i+1, width), point(i+.003, width)]
            material = "brass" if i == count-1 and width > 30 else mat
            if cross:
                solid(s, HALL, material, *[[(d, y+u, h) for u, h in profile] for d in (x-depth/2, x+depth/2)])
            else:
                plate(s, HALL, material, [(x+u, h) for u, h in profile], y, depth)
    if not cut:
        s.box(HALL, "brass" if width>30 else mat, (x, y, z+rise+width*.5),
              (depth if cross else width*1.12, width*1.12 if cross else depth, width*1.45), width*.08)


def window(s, x, y, z, w, h, lamp, side):
    # Deep black reveals, bright slits, and an inset two-light lancet.
    plate(s, HALL, "dark", [(x-w, z), (x+w, z), (x+w, z+h*.77), (x, z+h), (x-w, z+h*.77)], y, 21)
    for k in (-1, 1):
        u = x+k*.38*w
        v = y+side*13
        s.lights.append((u,v+side*9,z+.39*h,.42*w,.62*h))
        plate(s, HALL, lamp, [(u-.21*w, z+.08*h), (u+.21*w, z+.08*h), (u+.21*w, z+h*.7),
                              (u, z+h*.775), (u-.21*w, z+.7*h)], v, 10)
        s.beam(HALL, "brass", (x+k*w, v, z+h*.765), (x, v, z+h), 16, 11)
        s.box(HALL, "ceramic", (x+k*w, v, z+h*.37), (12, 22, h*.79))
    s.box(HALL, "brass", (x, y+side*23, z+h*.48), (w*2, 12, 15))
    s.box(HALL, "ceramic", (x, y, z), (w*2.6, 54, 25), 4)


def pinnacle(s, x, y, base, top, r, ruined=False):
    h = top-base
    shaft(s, "basalt", x, y, base, base+.24*h, r, r*.9)
    shaft(s, "brass", x, y, base+.2*h, base+.23*h, r*1.12, r*1.06)
    if ruined:
        for i in range(8):
            u, v = polar(r*.67, 45*i)
            p = base+h*(.31+.2*cos(i*1.16))
            s.beam(HALL, "rust", (x+u, y+v, base+.15*h), (x+1.4*u, y+v, p), 13)
            if i%3:
                shaft(s, "ceramic", x+u, y+v, base+.22*h, p-20, r*.32, r*.08, 5)
        return
    shaft(s, "dark", x, y, base+.23*h, base+.85*h, r*.97, r*.07)
    for i in range(8):
        u, v = polar(r*.9, 45*i+22.5)
        s.beam(HALL, "brass", (x+u, y+v, base+.23*h), (x, y, base+.9*h), r*.095)
    for t, w in ((.34, .9), (.55, .57), (.69, .33), (.82, .14)):
        shaft(s, "brass", x, y, base+t*h, base+t*h+16, r*w*1.05, r*w)
    shaft(s, "brass", x, y, base+.81*h, top, r*.13, 2)
    shaft(s, "fault_amber", x, y, base+.865*h, base+.89*h, r*.12, r*.1)


def service_base(s, x, y, sign, side):
    # Retrofitted coolant manifolds. Keep service fittings on the diagonal
    # cheeks so that none intrude into the east-west passage.
    for low, high, a, b, mat in ((6, 42, 313, 311, "concrete_dark"), (42, 54, 311, 302, "brass"),
                                 (132, 146, 300, 298, "dark"), (207, 224, 289, 296, "ceramic")):
        shaft(s, mat, x, y, low, high, a, b)
    for k in (-1, 1):
        def pos(r, offset, z):
            a, b = (r-offset)*.707107, (r+offset)*.707107
            return x-sign*a, y+side*k*b, z
        tilt = (0, 0, -45*sign*side*k)
        s.box(HALL, "dark", pos(267, 0, 129), (34, 154, 147), 5, tilt)
        s.box(HALL, "rust", pos(284, 0, 131), (9, 142, 136), 2, tilt)
        for i in range(-2, 3):
            s.box(HALL, "brass", pos(295, 0, 130+i*17), (15, 114, 8), 1.5, tilt)
        for d in (-86, 86):
            for z in (49, 198):
                s.cyl(HALL, "brass", pos(261, d, z), pos(307, d, z), 15, 12)
            s.cyl(HALL, "dark", pos(298, d, 40), pos(298, d, 207), 11, 12)
            s.cyl(HALL, "fault_cyan", pos(306, d, 94), pos(306, d, 160), 4, 8)


def pier(s, sign, side, height, ruined):
    x, y = 1775*sign, 698*side
    rng = Random(height)
    shaft(s, "basalt", x, y, -133, 238, 301, 272)
    service_base(s, x, y, sign, side)
    shaft(s, "ceramic", x, y, 220, 281, 282, 251)
    shaft(s, "basalt", x, y, 265, 2100, 252, 244)
    for j in (-1, 1):
        window(s, x, y+j*227, 498, 83, 780, "fault_warm" if side*j<0 else "rust", j)
        # Steel patches applied to load-bearing ribs, bolt heads and oxidised ties.
        for k in (-1, 1):
            u, v = x+k*174, y+j*178
            shaft(s, "ceramic", u, v, 212, 1870, 65, 52)
            for z in (305, 467, 1390, 1650):
                shaft(s, "rust", u, v, z, z+41, 75, 75)
                shaft(s, "brass", u, v, z+41, z+53, 74, 69)
            if k == sign:
                s.box(HALL, "rust", (u, v+j*61, 695), (79, 17, 363), 3)
                for t in (-1, 1):
                    for z in range(550, 860, 70):
                        s.cyl(HALL, "brass", (u+24*t, v+j*63, z), (u+24*t, v+j*77, z), 7, 6)
            else:
                s.cyl(HALL, "brass", (u+k*60, v, 273), (u+k*60, v, 1750), 16, 10)
                s.cyl(HALL, "fault_cyan", (u+k*77, v, 350), (u+k*77, v, 630), 6, 8)
    # A stack of receding lanterns, with open ribbed drum above the broken crown.
    top = height*.72
    for i, (a, b, r) in enumerate(((1800, 3350, 240), (3350, 4700, 208), (4700, top, 185))):
        shaft(s, "basalt", x, y, a, b, r, r)
        shaft(s, "ceramic", x, y, a-110, a, r*1.11, r*1.27)
        shaft(s, "brass", x, y, a, a+53, r*1.25, r*1.23)
        for j in (-1, 1):
            for k in (-1, 1):
                u, v = x+k*.81*r, y+j*.81*r
                shaft(s, "ceramic", u, v, a, b-70, r*.21, r*.17)
                if i == 1:
                    pinnacle(s, u, v, b-177, b+900, r*.26, ruined and k==1)
            if b-a>550:
                window(s, x, y+j*.922*r, a+200, r*.38, b-a-380,
                       "fault_amber" if (i==2 and not ruined) else "rust", j)
            shaft(s, "brass", x+j*r, y, a, b, r*.16, r*.11)
    shaft(s, "ceramic", x, y, top-117, top+60, 213, 287)
    shaft(s, "dark", x, y, top+55, top+126, 286, 282)
    for i in range(8):
        u, v = polar(219, i*45+22.5)
        pinnacle(s, x+u, y+v, top+73, top+rng.uniform(700, 1150), 43, ruined and i%2)
    pinnacle(s, x, y, top+75, height, 209, ruined)


def buttress(s, sign, side, height, broken):
    x, y = sign*2810, side*715
    shaft(s, "basalt", x, y, -390, 274, 240, 199)
    shaft(s, "ceramic", x, y, 235, 328, 223, 180)
    shaft(s, "basalt", x, y, 303, height, 183, 141)
    for j in (-1, 1):
        for k in (-1, 1):
            shaft(s, "ceramic", x+110*j, y+110*k, 297, height-5, 43, 29)
        window(s, x, y+161*j, 569, 57, 818, "rust", j)
    for z in (476, 1770, height-99):
        shaft(s, "brass", x, y, z, z+48, 200, 197)
    pinnacle(s, x, y, height-78, height+1870, 179, broken)
    for z in (530, 1750):
        arch(s, (sign*2290, y, z), 393, 870, 105, 211, "basalt", cut=6 if broken and z>600 else 0)
        arch(s, (sign*2290, y, z), 393, 870, 28, 230, "ceramic", cut=6 if broken and z>600 else 0)
    for dz in (0, 1300):
        # Cantilevered arcades push the high nave loads into outlying pinnacles.
        for i in range(9):
            if broken and dz and i in (3, 4, 5):
                continue
            def point(k, lift):
                t = k/9
                return sign*(2750-t*833), height-1580+dz+lift+1450*t-310*t*t
            for m, a, b, d in (("basalt", 0, 185, 153), ("ceramic", 182, 236, 174),
                               ("brass", 234, 255, 176)):
                plate(s, HALL, m, [point(i, a), point(i+1, a), point(i+1, b), point(i, b)], y, d)
            if i%2 == 1 and not dz:
                u, h = point(i, 227)
                shaft(s, "ceramic", u, y, h-40, h+1110, 31, 21)
    # Crumbled ashlar and split rebar beneath a failed arch.
    rng = Random(height)
    if broken:
        for _ in range(33):
            u = sign*rng.uniform(2070, 2580)
            v = side*rng.uniform(540, 849)
            h = rng.uniform(34, 126)
            s.box(HALL, rng.choice(("basalt", "concrete_dark", "ceramic")), (u, v, h*.17),
                  (h, h*.8, h*.62), 6, (rng.uniform(-22, 22), rng.uniform(-28, 28), rng.uniform(-65, 65)))


def transept(s, sign):
    x = sign*1775
    y = -66 if sign<0 else 0
    for offset, w, d, m in ((0, 164, 403, "basalt"), (0, 49, 445, "ceramic"),
                             (0, 17, 468, "brass")):
        arch(s, (x+offset, y, 984), 556-y, 898, w, d, m, cross=True)
    for j in (-1, 1):
        for k in (-1, 1):
            u = x+j*221
            v = y+k*(527-y)
            s.cyl(HALL, "brass", (u, v, 241), (u, v, 1098), 27, 10)
            s.cyl(HALL, "dark", (u, v, 245), (u, v, 404), 40, 10)
        s.beam(HALL, "rust", (x, y, 1960), (x, j*578, 2350), 68)
    arch(s, (x, 0, 2330), 617, 933, 69, 96, "ceramic", cross=True, cut=7 if sign<0 else 0)


def facade(s, side):
    y = side*691
    for r, h, width, depth, m in ((1570, 2600, 184, 253, "basalt"), (1570, 2600, 68, 298, "ceramic"),
                                  (1570, 2600, 21, 316, "brass"), (1530, 2490, 28, 100, "brass")):
        arch(s, (0, y, 1640), r, h, width, depth, m, cut=4 if side<0 else 0, count=18)
    # Rose tracery suspended over a second lower vault.
    z = 3130
    for r, w, d, m in ((78, 32, 149, "fault_amber"), (120, 36, 178, "brass"),
                       (552, 37, 101, "brass"), (604, 60, 124, "ceramic"), (663, 16, 147, "brass")):
        arc(s, HALL, m, (0, y, z), r, r+w, d)
    for i in range(12):
        if side<0 and i in (1, 2, 3):
            continue
        a = i*30
        for r, w, rad, m in ((340, 15, 87, "brass"), (485, 13, 65, "ceramic")):
            u, v = polar(r, a)
            arc(s, HALL, m, (u, y, z+v), rad-w, rad, 67, count=16)
        u, v = polar(153, a+15)
        p, q = polar(615, a+15)
        s.beam(HALL, "ceramic", (u, y, z+v), (p, y, z+q), 65, 28)
        p, q = polar(588, a)
        s.cyl(HALL, "fault_cyan", (p, y-85, z+q), (p, y+85, z+q), 23, 8)
    arch(s, (0, y, 1545), 1580, 869, 77, 199, "basalt", count=20)
    arch(s, (0, y, 1545), 1580, 869, 25, 213, "ceramic", count=20)
    for j in (-1, 1):
        x = 1010*j
        arc(s, HALL, "brass", (x, y, 2615), 312, 347, 103, count=40)
        arch(s, (x, y, 2280), 353, 807, 38, 80, "ceramic")
        for k in (-1, 1):
            s.beam(HALL, "brass", (x+k*206, y, 2352), (x, y, 2902), 52, 25)
        # Catenaries and ripped cables are asymmetric reminders of the evacuation.
        for cable in range(2):
            offset = side*(194+cable*46)
            start = (j*1600, y+offset, 3630-370*cable)
            for i in range(1, 17):
                t = i/16
                slack = 4*t*(1-t)*(890+side*j*275+320*cable)
                end = (j*(1600-1075*t), y+offset*(1-t), 3630-370*cable+(370*cable-210)*t-slack)
                s.cyl(HALL, "dark", start, end, 9 if cable else 14, 6)
                start = end
    if side>0:
        pinnacle(s, 0, y, 4270, 5970, 135)
        for j in (-1, 1):
            pinnacle(s, j*633, y, 3770, 4780, 81)


def build():
    s = Station()
    s.lights = []
    pavement(s)
    for sign in (-1, 1):
        transept(s, sign)
        facade(s, sign)
        for side in (-1, 1):
            vertices = s.groups[HALL].vertices
            first = len(vertices)
            first_light = len(s.lights)
            height = {(-1, 1): 12700, (1, 1): 8100, (-1, -1): 7650, (1, -1): 10050}[sign, side]
            pier(s, sign, side, height, height==8100)
            buttress(s, sign, side, 3990+sign*315+side*111, sign*side<0)
            if sign == side == -1:
                # A shallower south-west bay makes room for the old road at N=-501.
                vertices[first:] = [(x, .68*y-316, z) for x,y,z in vertices[first:]]
                s.lights[first_light:] = [(x,.68*y-316,z,w,h) for x,y,z,w,h in s.lights[first_light:]]
    astrolabe(s)
    return s
