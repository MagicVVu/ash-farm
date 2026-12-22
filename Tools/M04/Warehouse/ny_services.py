"""Civic buildings and public space for the four boroughs, in metres.

The origin of each design is the centre of its clear plot. The approach is
from -Y. Uniform scaling preserves the circular sections on narrow lots.
"""
from math import cos, sin, tau

import ny_civic_rooms as rooms


class _Lot:
    def __init__(self, d, rng, district, x, y, scale):
        self.d, self.rng, self.district = d, rng, district
        self.x, self.y, self.s = x, y, scale

    def at(self, p):
        x, y, z = p
        # The sidewalk slab in lost_city._streets rises 10.6 cm above the road.
        return self.x + x*self.s, self.y + y*self.s, .106 + z*self.s

    def box(self, mat, x, y, z, w, h, t, rot=(0, 0, 0)):
        self.d.block(mat, self.at((x, y, z)), (w*self.s, h*self.s, t*self.s), rot=rot)

    def beam(self, mat, a, b, width, depth=None):
        self.d.beam(mat, self.at(a), self.at(b), width*self.s, (depth or width)*self.s)

    def tube(self, mat, a, b, radius, sides=8):
        self.d.tube(mat, self.at(a), self.at(b), radius*self.s, sides)

    def mesh(self, mat, vertices, faces):
        self.d.surface(mat, [self.at(p) for p in vertices], faces)

    def sign(self, mat, text, x, y, z, height):
        self.d.sign(mat, text, self.at((x, y, z)), height*self.s)

    def entry(self, kind, outside, door, inside):
        self.d.entry(kind, self.at(outside), self.at(door), self.at(inside))

    def taper(self, mat, rings, sides=12):
        """Stack offset elliptical sections for roofs and chimneys."""
        verts = []
        for x, y, z, rx, ry in rings:
            for i in range(sides):
                a = tau*i/sides
                verts.append((x + rx*cos(a), y + ry*sin(a), z))
        faces = [tuple(reversed(range(sides))), tuple(range(len(verts)-sides, len(verts)))]
        for i in range(len(verts)-sides):
            j = i + 1 if (i+1) % sides else i+1-sides
            faces.append((i, j, j+sides, i+sides))
        self.mesh(mat, verts, faces)


def _ruin(p, x, y):
    """A collapsed bay with protruding rebar. Keep the middle of the approach open."""
    p.box("concrete_dark", x, y, .61, 5.9, 1.25, .66, (13, 17, -8))
    for i in range(2):
        p.beam("rust", (x-2, y+.25*i, 1.25), (x-3.8, y-.4+i, 2.2+i*.4), .11)
    for _ in range(7):
        p.box(p.rng.choice(("concrete", "shale", "rust")), x+p.rng.uniform(-3, 3),
              y+p.rng.uniform(-1.3, 1.3), .18, p.rng.uniform(.55, 1.8), .63, .42,
              (p.rng.randrange(-25, 26), 14, p.rng.randrange(180)))


def _entry(p, title, trim, x=0, y=-7, width=10):
    # The leaves have been torn off their tracks and propped against the wall.
    p.box("floor", x, y-1.6, .018, width-.7, 3.9, .036)
    for side in (-1, 1):
        u = x + side*2.39
        p.box(trim, u, y-.36, 1.54, 1.28, .16, 3, (0,side*3,0))
        p.box("dark", u+side*.03, y-.46, 2.12, 1, .07, 1.43, (0,side*3,0))
        p.box("brass", u-side*.42, y-.52, 1.12, .11, .16, .55)
        p.beam("rust", (x+side*width*.42, y, 5.35), (x+side*width*.42, y-2.7, 3.82), .12)
    p.box("concrete_dark", x, y-1.42, 3.75, width+.2, 3, .32)
    p.box(trim, x, y-2.92, 4.24, width, .36, 1.13)
    p.box("fault_amber" if (int(p.x)//48+int(p.y)//40)%2 else "warm", x-1.5, y-3.02, 3.64, 2, .14, .08)
    p.sign("paper", title, x, y-3.13, 4.25, min(.81, width/(len(title)+1)))


def _public(p, kind):
    # Deep black window reveals behind the masonry grid, with lost corner mullions.
    levels, wall, trim, title = {
        "hospital": (5, "ceramic", "oxblood", "EMERGENCY"),
        "school": (3, "rust", "ochre", "PUBLIC SCHOOL"),
        "police": (4, "concrete_dark", "painted", "PRECINCT"),
        "shelter": (2, "concrete", "olive", "RELIEF  POST"),
    }[kind]
    height = 3.8*levels
    rooms.shell(p,kind,wall,trim,0,-7,12,27.6,3.56)
    rooms.public(p,kind,trim)
    p.box("ink", 0, 2.5, height/2+1.9, 26, 17.7, height-3.8)
    for i in range(levels):
        z = 3.8*i
        p.box("floor", 0, 2.5, z+3.71, 28, 19.5, .3)
        if i > 0:
            # The solid sill used to put an invisible collision plane at
            # chest height across the entire hospital/school floor.
            for side in (-1,1):
                p.box(wall, 0, 2.5+side*9.41, z+.87, 27.6, .18, 1.74)
                p.box(wall, side*13.71, 2.5, z+.87, .18, 18.64, 1.74)
            p.box(trim, 0, -7.05, z+1.36, 27.4, .2, .24)
            x = p.rng.choice((-10.5, -6.3, 6.3, 10.5))
            p.beam("wood", (x-1.7, -6.65, z+1.6), (x+1.7, -6.65, z+3.6), .21)
    for x in range(-13, 14, 4):
        bottom = 3.52 if abs(x)<2 else 0
        p.box(wall, x, -6.66, (height+bottom)/2, .55, 1.23, height-bottom+.3)
        p.box("concrete_dark", x, 11.57, height/2, .65, .93, height)
    for side in (-1, 1):
        for y in (-5, .3, 5.6, 10.9):
            p.box(wall, side*13.19, y, height/2, .78, .71, height)
    _entry(p, title, trim)
    _ruin(p, 10, -10.5)
    if kind == "hospital":
        # Lift core, emergency cross and stranded rooftop landing pad.
        p.box("ceramic", -8.65, -6.55, 11.25, 5.85, 4.9, 22.5)
        p.box("oxblood", -8.65, -9.06, 18.5, 5.6, .2, 5.7)
        for w, h in ((4.1, 1.17), (1.17, 4.1)):
            p.box("warm", -8.65, -9.22-.01*w, 18.5, w, .18, h)
        p.tube("old_paint", (4, 2, 19), (4, 2, 19.34), 7.8, 20)
        p.tube("tarmac", (4, 2, 19.34), (4, 2, 19.38), 7.33, 20)
        for x in (1.9, 6.1):
            p.box("white", x, 2, 19.41, .93, 7.7, .06)
        p.box("white", 4, 2, 19.41, 3.3, .87, .06)
        for x in (-12, -9):
            p.tube("steel", (x, 6, 19), (x, 6, 22), 1.3)
    elif kind == "school":
        # Stripped pitched roof and bell tower.
        for y in (-6.8, -2, 2.6, 7.3, 12):
            for side in (-1, 1):
                p.beam("wood", (0, y, 15.8), (side*14, y, 11.5), .42, .57)
        p.box("oxblood", -7, 2.5, 13.7, 14.7, 19.6, .23, (0, -17, 0))
        p.box("rust", 7, 7, 13.7, 14.7, 10, .3, (0, 17, 0))
        p.box("concrete", 0, -5.5, 11.2, 5, 5, 12.8)
        p.tube("paper", (0, -8, 14.6), (0, -8.36, 14.6), 1.76, 16)
        p.beam("ink", (0, -8.46, 14.6), (.81, -8.46, 15.34), .16)
        p.beam("ink", (0, -8.46, 14.6), (0, -8.46, 13.26), .16)
        p.taper("patina", [(0,-5.5,17.6,3.42,3.42),(0,-5.5,21,.21,.21)], 8)
    elif kind == "police":
        # Communications mast above a sandbagged checkpoint.
        p.box("concrete", -7, 3, height+1.7, 8, 7, 3.4)
        for x in (-8.4, -5.6):
            p.beam("steel", (x, 3, height+3), (-7, 3, height+14), .36)
        for i in range(5):
            p.box("steel", -7, 3, height+4.5+i*1.8, 3.3-.43*i, .27, .24)
        p.tube("zinc", (-7, 3, height+11), (-7.6, 3, height+17), .11)
        for i in range(4):
            p.box("concrete_dark", -12+i*2.5, -11.5, .71, 2.3, 1, 1.44)
            p.box("old_paint", -12+i*2.5, -12.02, .93, 2.3, .1, .25)
    else:
        for y in (-1.7, 5.6):
            p.box("olive", -3, y, height+.49, 17, 5, 1.1, (-3, 0, 0))
        for x in (-12.6, -7.4):
            p.tube("steel", (x,-12,0), (x,-12,3.1), .12)
        p.box("canvas", -10, -9.5, 3.65, 6.6, 6, .18, (12, 0, 0))
        for i in range(5):
            p.box("wood", -12+i*1.04, -8.6, .66, .98, 1.55, 1.32)


def _fire(p):
    rooms.shell(p,"fire","oxblood","steel",2,-7,12,23,6.12,5.4,4.65)
    rooms.fire(p)
    p.box("oxblood", 0, 2.5, 8.55, 27, 19, 4.5)
    for z in (6.3, 10.85):
        p.box("concrete", 0, 2.5, z, 27.7, 19.6, .45)
    for x in (-5, 2, 9):
        low = 4.75 if x==2 else 0
        p.box("ink", x, -7.2, (5.8+low)/2, 6, .62, 5.8-low)
        p.box("rust", x, -7.6, (5.78+low)/2, 5.45, .31, 5.78-low)
        for i in range(4 if x==2 else 0,5):
            p.box("dark" if i == 3 else "steel", x, -7.8, 1.3+i*.96,
                  5.43, .1, .65 if i == 3 else .11)
        p.box("ink", x, -7.12, 8.55, 4.97, .33, 2.72)
        p.box("steel", x, -7.34, 8.55, .21, .14, 2.73)
        p.box("warm", x, -7.75, 6.04, 1.2, .17, .16)
    p.box("dark", 2, -7.6, 11.4, 13, .83, 1.85)
    p.sign("paper", "ENGINE  CO.  42", 2, -8.05, 11.4, 1.06)
    p.box("rust", -11.6, -.4, 12.25, 6, 15, 12.5)
    # Open the hose tower into a drying alcove inside the engine bay.
    p.box("rust", -11.6, -7.46, 3, 6, .88, 6)
    p.box("rust", -14.34, 2.5, 3, .52, 19.3, 6)
    p.box("concrete", -11.83, 11.8, 3, 5.54, .4, 6)
    p.box("concrete", -11.83, 9.49, 6.06, 5.54, 4.9, .42)
    for z in (7, 13.6, 18.59):
        p.box("concrete", -11.6, -.4, z, 6.5, 15.4, .54)
    for z in (3.4, 10.1, 16.13):
        p.box("ink", -11.6, -8, z, 3.3, .36, 3.31)
        p.box("steel", -11.6, -8.24, z, .23, .27, 3.32)
    p.tube("steel", (-11.6, 0, 18.8), (-11.6, 0, 21.8), 2.45, 12)
    p.taper("rust", [(-11.6,0,21.8,2.74,2.74),(-11.6,0,23,.32,.32)])
    _ruin(p, 9, -10.55)


def _utility(p, kind):
    trim, title = {"power": ("ochre", "SUBSTATION"), "water": ("patina", "PUMP HOUSE"),
                   "waste": ("olive", "SANITATION")}[kind]
    rooms.shell(p,kind,"concrete_dark",trim,-9.65,-7.5,10.6,12.2,7.06)
    rooms.utility(p,kind,trim)
    p.box("rust", -9.65, 1.55, 7.15, 12.7, 18.64, .41)
    for y in (-5.7, .4, 6.5):
        p.box("ink", -9.65, y, 7.97, 10, 3, 1.41)
        p.box("steel", -9.65, y, 8.76, 10.35, 4.03, .27, (18, 0, 0))
    _entry(p, title, trim, -9.65, -7.5, 9.4)
    if kind == "water":
        for x in (2, 11):
            for dx in (-2.8, 2.8):
                for dy in (-2.8, 2.8):
                    p.beam("rust", (x+dx, 5+dy, 0), (x+dx*.84, 5+dy*.84, 9), .42)
                p.beam("steel", (x+dx, 2.2, 1), (x-dx, 2.42, 8.7), .22)
            p.tube("patina", (x, 5, 8.9), (x, 5, 15.7), 4.1, 16)
            for z in (9.1, 10.3, 14.5, 15.6):
                p.tube("rust", (x, 5, z), (x, 5, z+.23), 4.24, 16)
            p.taper("steel", [(x,5,15.7,4.31,4.31),(x,5,17.3,.36,.36)])
            p.tube("zinc", (x, 4, 1.5), (x, 4, 9), .67)
            p.tube("rust", (x, 4, 1.5), (x,-5,1.5), .67)
            p.tube("zinc", (x,-5,1.5), (x,-5,0), .67)
            for y in (-3.7, -.41):
                p.tube("steel", (x,y,1.5), (x,y+.33,1.5), .83)
    elif kind == "power":
        for x in (1.2, 7.7):
            p.box("steel", x, -2, 2.55, 4.8, 7, 5.1)
            for y in range(-5, 2):
                p.box("dark", x, y, 2.47, 5.52, .19, 4.68)
            for y in (-4, -2, 0):
                p.tube("ceramic", (x,y,5), (x,y,6.64), .43)
                p.tube("steel", (x,y,6.53), (x,y,6.99), .56)
        for x in (-.4, 13.6):
            for side in (-1, 1):
                p.beam("rust", (x+side*2.08, 7.1, 0), (x, 7.1, 16), .4)
                for i in range(3):
                    w = 1.99-.56*i
                    p.beam("steel", (x+side*w, 7.1, .6+4*i), (x-side*(w-.5), 7.1, 4.6+4*i), .2)
        for z in (11, 13.5, 15.6):
            p.box("steel", 6.6, 7.1, z, 18.7, .87, .37)
            for x in (2, 7, 12):
                p.tube("ceramic", (x, 7.1, z), (x, 7.1, z+1.31), .29)
        p.beam("rubber", (7,7,14.8), (7.7,-2,6.9), .11)
    else:
        # Dry sanitation plant. Drifts of dust bury the idle settling tanks.
        for i, height in enumerate((24, 14.6, 21)):
            x = .5+5.7*i
            p.taper("rust", [(x,8,0,2.56,2.56),(x,8,height,1.4,1.4)])
            for j in range(2):
                z = height-4.9+3.7*j
                p.tube("concrete", (x,8,z), (x,8,z+1.31), 1.45+1.2*(height-z)/height)
            p.tube("ink", (x,8,height), (x,8,height+.15), 1.17)
        for x in (1.6, 11.6):
            p.tube("concrete", (x,-2.8,0), (x,-2.8,2.7), 4.67, 16)
            p.tube("gravel", (x,-2.8,2.7), (x,-2.8,2.78), 4.25, 16)
            for side in (-1,1):
                p.taper("sandstone", [(x+side*2.27,-2.8,2.77,1.59,2.81),
                                      (x+side*2.65,-1.63,3.56,.42,.25)], 7)
            p.tube("rust", (x,-2.8,2.78), (x,-2.8,4.22), .61)
            p.tube("zinc", (x,-2.8,4.22), (x,-2.8,4.58), .93)
            p.box("steel", x, -2.8, 3.14, 1.11, 9.21, .27)
            for dx in (-.53,.53):
                p.beam("rust", (x+dx,-7.4,3.96), (x+dx,1.8,3.96), .12)
                for y in (-7.4,1.8):
                    p.beam("rust", (x+dx,y,2.66), (x+dx,y,4), .13)
            p.tube("rust", (x,1.6,2), (x,6,2), .49)
    _ruin(p, 8.5, -10.62)


def _market(p):
    # Two rows of repaired awnings, with the aisle left clear for the player.
    rooms.shell(p,"market","concrete_dark","rust",0,7.15,12.25,30,4.94,4.3)
    rooms.market(p)
    p.box("rust", 0, 9.7, 5, 30.8, 5.7, .56)
    p.box("ink", 0, 7, 4.85, 14, .37, 1.52)
    p.sign("paper", "FARM  MARKET", 0, 6.77, 4.85, .98)
    for side in (-1, 1):
        x = side*9
        p.box("dark", x, 7, 2, 9, .39, 4)
        for i in range(3):
            y = -9+6*i
            trim = p.rng.choice(("ochre", "olive", "oxblood", "patina"))
            for u in (-5.4, 5.4):
                p.beam("rust", (x+u,y-2.53,0), (x+u,y-2.53,3.32), .19)
            p.beam("steel", (x-5.4,y-2.53,3.24), (x+5.4,y-2.53,3.24), .16)
            for j in (-1,1):
                p.box(trim if j == side else "canvas", x+2.92*j, y, 3.85,
                      6.1, 5.78, .17, (0, 12*j, 0))
            p.box("wood", x-side*3.35, y, .64, 1.56, 4.76, 1.28)
            for j in range(3):
                p.box(p.rng.choice(("wood","straw","olive")), x-side*3.4, y+1.42*(j-1),
                      1.56, 1.24, 1.25, .59, (0,0,p.rng.randrange(-7,8)))
    _ruin(p, 9, 5.96)


def _clock(p, y, z, r):
    p.tube("brass", (0,y,z), (0,y-.59,z), r, 24)
    p.tube("paper", (0,y-.59,z), (0,y-.64,z), r*.86, 24)
    for a in (.95, 3.5):
        p.beam("ink", (0,y-.7,z), (sin(a)*r*.71,y-.7, z+cos(a)*r*.71), .17)


def _civic(p, kind):
    station = kind == "station"
    # Side galleries flank a recessed portico.
    rooms.shell(p,kind,"concrete","brass",0,-5.2,11.8,30,5.22,4.75,3.8)
    p.box("concrete", 0, 3.3, 7.95, 30, 17, 4.9)
    for z in (5.5, 10.45):
        p.box("concrete_dark", 0, 3.3, z, 30.8, 17.8, .56)
    for side in (-1,1):
        for z in (3, 8):
            p.box("ink", side*11.8, -5.31, z, 5.2, .4, 3.23)
            p.box("concrete", side*11.8, -5.61, z, .49, .31, 3.4)
            if z>3:
                p.box("dark", side*15.06, 3.3, z, .22, 14.7, 2.96)
        for y in (-1, 3.3, 7.6):
            p.box("concrete", side*15.23, y, 5.31, .32, .55, 10.2)
    p.box("ink", 0, -5.4, 7.1, 16.8, .63, 6.04)
    # Central portico slabs have subsided to sidewalk level. Keep the side steps.
    for side in (-1,1):
        for i in range(5):
            p.box("floor", side*5.2, -8.8+i*.44, .09+.18*i, 7.4, 8.06-.88*i, .18)
    p.box("floor", 0, -8.8, .018, 3, 8.06, .036)
    for x in (-7.5, -4.5, -2.15, 2.15, 4.5, 7.5):
        if x == 4.5:
            p.tube("concrete", (x,-8,.9), (x,-8,2.4), .68)
            continue
        p.tube("ceramic", (x,-8,.88), (x,-8,10.6), .59)
        p.box("concrete", x, -8, 10.1, 1.66, 1.66, .89)
    p.box("concrete", 0, -6.8, 11.27, 18.8, 6.12, 1.57)
    title = "CITY  HALL"
    if station:
        title = {"Midtown": "PENN STATION" if p.x < 150 else "GRAND CENTRAL",
                 "Downtown": "FULTON", "Harlem": "HARLEM", "Bronx": "MELROSE",
                 "Brooklyn": "ATLANTIC TERMINAL",
                 "Queens": "JFK" if p.y < 200 else "JAMAICA" if p.x > 950 else "LIC"
                 }[p.district]
        # The train shed is a partly uncovered barrel vault with exposed ribs.
        for i in range(10):
            def arc(j, y):
                a = tau*j/20
                return 10*cos(a), y, 10.7+6.62*sin(a)
            for y in (-7.75, -1, 5, 11.55):
                p.beam("rust", arc(i,y), arc(i+1,y), .42)
            if i not in (2, 3, 7):
                p.mesh("steel", [arc(i,-7.75), arc(i,11.55), arc(i+1,11.55), arc(i+1,-7.75)],
                       [(0,1,2,3)])
            p.mesh("dark", [(0,-7.7,10.7), arc(i,-7.7), arc(i+1,-7.7)], [(0,1,2)])
        _clock(p, -8.12, 14.36, 2.04)
    else:
        p.mesh("ceramic", [(x,y,z) for y in (-9.85,-4.5)
                           for x,z in ((-9.5,12),(9.5,12),(0,15.4))],
               [(0,1,2),(5,4,3),(0,3,4,1),(1,4,5,2),(2,5,3,0)])
        p.tube("concrete", (0,1,10.7), (0,1,17.8), 4, 16)
        for i in range(12):
            a = tau*i/12
            p.box("dark", 4*cos(a), 1+4*sin(a), 15.46, .23, 1.07, 3.37, (0,0,i*30))
        p.taper("patina", [(0,1,17.7,4.55,4.55),(0,1,19.8,3.94,3.94),
                           (0,1,21.8,2.05,2.05),(0,1,22.4,.75,.75)], 16)
        p.tube("brass", (0,1,22.2), (0,1,25.7), .22)
        _clock(p, -9.86, 13.38, 1.03)
    p.sign("ink", title, 0, -9.91, 11.32, 1.1)
    rooms.assembly(p,title,station)
    _ruin(p, 12.5, -9.51)


def _theatre(p):
    rooms.shell(p,"theatre","rust","brass",0,-7.5,11.3,27,5.76)
    rooms.theatre(p)
    p.box("rust", 0, 1.9, 9.88, 27, 18.8, 8.24)
    p.box("concrete_dark", 0, 6, 11.5, 21, 11, 11.5)
    for side in (-1, 1):
        for z in (8, 12):
            p.box("dark", 13.57*side, 2, z, .22, 15, 1.84)
        for i in range(3):
            x = side*(5.5+3*i)
            height = 20-i*2.5
            p.box("concrete", x, -7.2, height/2, 2.7, 3.44, height)
            p.box("brass", x, -8.96, height/2, .51, .23, height-.6)
            p.box("ink", x, -9.11, 8.6, 1.5, .26, 5.51)
    _entry(p, "LAST  SHOW", "oxblood", 0, -7.5, 8)
    p.box("brass", 0, -9.65, 5.05, 19, 5.1, .6)
    p.box("ink", 0, -10, 6.14, 18.89, 4.34, 1.77)
    title = "B R O A D W A Y" if p.district=="Midtown" else p.district.upper()+"  THEATRE"
    p.sign("paper", title, 0, -12.22, 6.12, 1.07)
    p.box("brass", 0, -9.65, 7.2, 19, 5.1, .4)
    for i in range(-11,12):
        if i not in (4, 5, 7, -8):
            p.box(("fault_amber","warm","ink","fault_warm")[i%4], i*.79, -12.25, 7.2, .25, .16, .23)
    p.box("oxblood", 0, -8, 15.5, 8.2, 2.13, 13.72)
    for i in range(5):
        p.box("brass", (i-2)*1.57, -9.14, 14.2, .32, .24, 12.2-abs(i-2)*2.54)
    p.tube("brass", (0,-9,15), (0,-9.7,15), 3.62, 16)
    p.tube("ink", (0,-9.7,15), (0,-9.93,15), 3.21, 16)
    for i in range(5):
        a, b = tau*i/5, tau*(i+2)/5
        p.beam("amber_arc", (2.55*sin(a),-10,15+2.55*cos(a)),
               (2.55*sin(b),-10,15+2.55*cos(b)), .21)
    _ruin(p, -13.2, -10.6)


def _depot(p):
    """Relief supplies under a sawtooth shed with a partially stripped repair bay."""
    trim = p.rng.choice(("rust","olive","oxblood","ochre"))
    # One jammed shutter above the western store, clear of the loading apron.
    rooms.shell(p,"depot","concrete_dark",trim,-6.6,-3.9,11.9,18.8,7.72,6,4.4)
    rooms.depot(p)
    p.box("floor", -6.6, 4, 7.62, 18.8, 15.8, .22)
    p.box("ink", -6.6, -4.08, 5.32, 6.87, .57, 1.64)
    p.box(trim, -6.6, -4.42, 5.23, 6.34, .24, 1.72)
    for i in range(4,6):
        p.box("dark", -6.6, -4.58, 1.53+i*.9, 6.29, .11, .085)
    for x in (-15.6,-10.24,-2.96,2.37):
        p.box("steel", x, -4.15, 3.97, .35, .61, 7.94)
    for x in (-12.94,-.27):
        p.box("dark", x, -4, 4.21, 4.32, .33, 1.71)
        p.beam("wood", (x-1.91,-4.27,3.31), (x+1.91,-4.27,5.07), .29)
    for j in range(3):
        y = -1.31+j*5.25
        p.box("dark", -6.6, y-1.93, 8.42, 18.4, .24, 1.54)
        p.box("rust" if j==1 else "steel", -6.6, y, 8.59, 19.57, 5.57, .32, (-16,0,0))
    for x in (-12.6,-7.1,-1.59):
        p.tube("steel", (x,9,8.5), (x,9,10.69), 1.18, 10)
        p.tube("rust", (x,9,10.69), (x,9,11.07), 1.47, 10)
    p.box("rust", -6.6, -5.57, 6.29, 14.6, 3.6, .43)
    p.box("ink", -6.6, -7.32, 7.13, 14.23, .48, 1.54)
    p.sign("paper", "RELIEF   DEPOT", -6.6, -7.61, 7.13, 1.1)
    for x in (-11.6,-1.6):
        p.box("fault_warm", x, -7.44, 6.21, 1.77, .22, .14)
        p.box("old_paint", x, -8.84, .031, .16, 8.69, .061)
    # Leave a gap between the two roof panels so the bent truss is visible.
    p.box("concrete_dark", 9.62, 10.98, 2.94, 13.38, .63, 5.88)
    for y in (-6,2,10.58):
        for x in (3.69,15.52):
            p.box("rust", x, y, 2.86, .46, .54, 5.72)
            p.beam("steel", (x,y,5.66), (9.6,y,8.33), .31)
            p.beam("rust", (x,y,4.15), (x+(.86 if x<9 else -.86),y,5.72), .24)
        p.box("dark", 9.6, y, 5.66, 12.58, .51, .31)
    p.box(trim, 6.45, 2, 6.91, 7.04, 17.81, .25, (0,-24,0))
    p.box("rust", 12.78, 6, 6.91, 7.04, 9.46, .29, (0,24,0))
    p.box("dark", 9.6, -6.23, 5.47, 10.63, .41, 1.06)
    p.sign("old_paint", "REPAIRS", 9.6, -6.49, 5.47, .72)
    p.entry("repairs",(5.7,-9,0),(5.7,-6,0),(5.7,4,0))
    # Wheel ramps, a stranded chassis, and dusty tyres stacked by the workbench.
    for x in (8.33,10.91):
        p.box("steel", x, 1.39, .28, .76, 6.77, .56)
        p.beam("tread", (x,-3.78,.1), (x,-1.96,.48), .76, .18)
        p.box("rust", x, 1.52, 1.24, .54, 5.47, .29)
        for y in (-.31,3.59):
            p.tube("rubber", (x-.28,y,1.29), (x+.28,y,1.29), .74, 10)
    p.box(trim, 9.62, 2.53, 1.84, 3.06, 2.37, .71)
    p.box("ink", 9.62, 2.46, 2.51, 2.87, 2.08, .88)
    p.box("rust", 9.62, 2.52, 3.04, 3.11, 2.41, .19, (4,-6,0))
    p.box("wood", 9.62, 9.16, .67, 8.71, 1.26, 1.34)
    for i in range(3):
        p.tube("rubber", (14.17,-2,.57*i), (14.17,-2,.57*i+.49), .83, 10)
        p.box("wood", -14.25, -10+1.88*i, .88, 2.17, 1.69, 1.76, (0,0,5*i))
    _ruin(p, 11.57, -10.43)


def _airport(p):
    code = "LGA" if p.y > 400 else "JFK"
    p.box("tarmac", 0, -32, .051, 175, 26, .12)
    p.box("tarmac", 0, 2, .045, 154, 24, .11)
    for x in (-64, 64):
        p.box("tarmac", x, -14.5, .04, 12, 11, .09)
        p.box("old_paint", x, -14.5, .13, .39, 17, .05)
    for side in (-1,1):
        p.box("white", 0, -32+side*11.7, .13, 171, .42, .04)
        for i in range(7):
            p.box("white", side*78, -41+i*3, .13, 8.5, 1.3, .04)
    for i in range(-6,7):
        if i != 4:
            p.box("white", i*11, -32, .13, 6.2, .81, .04)
    # Broken concrete ribs above a concourse and passenger boarding bridges.
    rooms.airport(p,code)
    p.box("dark", -7, 29, 7, 103, 26.4, 4.42)
    for i in range(10):
        x = -54+10.4*i
        p.box("floor", x, 15.2, 6.78, 1.25, 2.01, 6.14)
        p.beam("ceramic", (x,9,14.4), (x,46,9.2), 1.12, 1.1)
        if i != 7:
            p.box("ceramic", x, 28.5, 11.7, 10.35, 36, .57, (-8,0,0))
    for x in (-50, -27, 9, 32):
        p.box("steel", x, 9, 5.68, 3.4, 15, 3.2)
        p.box("rust", x, 1.5, 4, 4.21, 4, 6.4)
    p.box("ink", -7, 10.3, 13, 24, 1.35, 5.11)
    p.sign("paper", code, -7, 9.59, 13, 4)
    p.tube("concrete", (60,27,4.5), (60,27,28), 3.7, 12)
    p.taper("concrete_dark", [(60,27,26,4,4),(60,27,30,8,8)])
    p.taper("ink", [(60,27,30,7.1,7.1),(60,27,34,8.9,8.9)])
    p.tube("ceramic", (60,27,34), (60,27,35), 9.13, 12)
    p.tube("steel", (60,27,35), (60,27,42), .39)
    p.box("signal", 60, 27, 42, .8, .8, .6)
    # Fuselage split at the root of the wing. Leave the runway itself clear.
    p.tube("ceramic", (-43,-5,2.4), (-21,-5,2.4), 2.63, 12)
    p.tube("ink", (-21,-5,2.4), (-20.8,-5,2.4), 2.35, 12)
    p.tube("ceramic", (-18,-6,2.4), (-7,-8,2.4), 2.58, 12)
    p.box("painted", -11, -7.5, 6.54, 4.14, .66, 9.6, (0,26,0))
    p.box("zinc", -26, -10.5, 1.07, 5.8, 15, .49, (-5,0,23))
    p.box("steel", -32, 1, .85, 5.33, 12, .52, (-7,0,-26))
    for i in range(8):
        p.box("ink", -41+2.53*i, -7.49, 3.06, 1.61, .46, .75)
    _ruin(p, -18, -11)


def _stadium(p):
    # Open bowl, two missing sections and a pair of tunnels behind home plate.
    p.box("brush", 0, 0, .042, 49, 35, .1)
    rooms.stadium(p)
    for i in range(4):
        a, b = tau*i/4, tau*(i+1)/4
        v = (11*cos(a), 11*sin(a)-3, .15)
        p.beam("straw", v, (11*cos(b),11*sin(b)-3,.15), 2.8, .16)
        p.box("paper", v[0], v[1], .28, 1.28, 1.28, .1, (0,0,45))
    for i in range(24):
        if i in (3, 4, 17, 18):
            continue
        def edge(j,r,z):
            a = tau*j/24
            return (24+15*r)*cos(a), (18+13*r)*sin(a), z
        for mat, r, z, s, u in (("concrete",0,0,0,2), ("painted",0,2,.45,7),
                               ("concrete_dark",.45,7,.57,7), ("rust",.57,7,1,13.3),
                               ("concrete",1,13.3,1,0)):
            p.mesh(mat, [edge(i,r,z), edge(i,s,u), edge(i+1,s,u), edge(i+1,r,z)], [(0,1,2,3)])
        p.beam("floor", edge(i,0,1.95), edge(i,1,13.44), 1.05, .44)
        p.beam("steel", edge(i,1,13.42), edge(i+1,1,13.42), .83, .56)
        p.beam("concrete_dark", edge(i,1,0), edge(i,1,13.52), 1.24)
    for x in (-25,25):
        for y in (-20,20):
            p.tube("steel", (x,y,9), (x,y,24), .55)
            p.box("dark", x, y, 24, 9, .7, 4)
            for j in (-1,1):
                p.box("zinc", x, y-.42, 24+j*.94, 8.13, .18, 1.47)
    p.box("ink", 0, 27, 16, 24, 1.69, 8.68)
    p.sign("old_paint", "BRONX" if p.district=="Bronx" else "QUEENS", 0, 26.08, 16.6, 3.1)
    _ruin(p, 10, 23.5)


def _salt_ground(p, w, h, large):
    """Polygonal salt crust in the exposed northeast quarter of each park."""
    r = p.rng
    cols,rows = (10, max(6, round(h/15))) if large else (5,4)
    dx,dy = .245*w/cols,.214*h/rows
    points = [[(.092*w+(i+r.uniform(-.24,.24))*dx, .10*h+(j+r.uniform(-.21,.21))*dy)
               for i in range(cols+1)] for j in range(rows+1)]
    for j in range(rows):
        for i in range(cols):
            if (i in (0,cols-1) or j in (0,rows-1)) and r.random()<.32:
                continue
            a,b,c,d = points[j][i],points[j][i+1],points[j+1][i+1],points[j+1][i]
            corners = (a,b,c,d)
            x,y = (sum(v)/4 for v in zip(*corners))
            # The exposed dark soil in the joints marks the drying cracks.
            p.mesh("bark", [(u,v,.071) for u,v in corners], [(0,1,2,3)])
            f = r.uniform(.85,.96)
            rim = [(x+f*(u-x),y+f*(v-y),r.uniform(.084,.14)) for u,v in corners]
            mat = r.choice(("gravel","bone","bone","ochre","canvas","sandstone"))
            p.mesh(mat,rim+[(x,y,r.uniform(.125,.26))],
                   [(0,1,4),(1,2,4),(2,3,4),(3,0,4)])
            if r.random()<.22:
                _grass(p,a[0],a[1],r.uniform(.61,1.42))


def _grass(p,x,y,size):
    # Dry grasses lean with the prevailing wind. Each spear has three sides.
    for j in range(4):
        a = tau*j/4
        u,v = x+.28*size*cos(a),y+.28*size*sin(a)
        p.mesh("straw" if j%2 else "brush",
               [(u-.11*size,v,.07),(u+.11*size,v,.07),(u,v+.22*size,.07),
                (u+(.52+.29*cos(a))*size,v+.27*sin(a)*size,size*(.76+.12*j))],
               [(0,1,3),(1,2,3),(2,0,3)])


def _wild_park(p, w, h):
    """Overgrown perimeter belts and an abandoned relief camp off the central walk."""
    r = p.rng
    cx,cy = -.21*w,-.19*h

    def mound(mat,x,y,z,a,b,rise,n=7):
        # Irregular fans form low grass hummocks, eroded sand and scorched ground.
        base = [(x+a*cos(i*tau/n)*r.uniform(.68,1), y+b*sin(i*tau/n)*r.uniform(.68,1), z)
                for i in range(n)]
        p.mesh(mat,base+[(x+.14*a,y-.19*b,z+rise)],[(i,(i+1)%n,n) for i in range(n)])

    def crown(x,y,z,a):
        base = [(x+a*cos(tau*i/6), y+a*.83*sin(tau*i/6), z+a*r.uniform(-.23,.23))
                for i in range(6)]
        p.mesh(r.choice(("olive","brush","brush","bark","straw")),base+
               [(x-.29*a,y,z+a*.75),(x+.14*a,y,z-a*.78)],
               [(i,(i+1)%6,6) for i in range(6)]+[((i+1)%6,i,7) for i in range(6)])

    def free(x,y):
        return (abs(x)>4.5 and abs(y)>4.5 and abs(abs(x)-.382*w)>2.4
                and abs(abs(y)-.36*h)>2.4 and (abs(x-cx)>16 or abs(y-cy)>7.4)
                and not (.085*w<x<.345*w and .095*h<y<.32*h)
                and not (-.28*w<x<-.07*w and 6<y<13))

    # Broken parallel ridges of windblown sand and grass crossing the salt flats.
    for j in range(4):
        for i in range(3):
            if r.random()<.19:
                continue
            x,y = w*(.115+.084*i),h*(.113+.058*j+.009*i)
            mound("sandstone" if i%2 else "ochre",x,y,.06,w*.055,h*.016,r.uniform(.61,1.84))
            _grass(p,x+2,y+.016*h,1.44)

    # Different heights break up the otherwise flat lawn. Keep the axial paths
    # and the remaining rectangular perimeter walk clear at ground level.
    for _ in range(int(w*h/64)):
        x,y = r.uniform(-w*.46,w*.46),r.uniform(-h*.45,h*.45)
        if not free(x,y):
            continue
        a = min(r.uniform(2.2,8.7),abs(x)-2.5,abs(abs(x)-w*.382)-1.5,w*.49-abs(x))
        b = min(r.uniform(3,11),abs(y)-2.5,abs(abs(y)-h*.36)-1.5,h*.49-abs(y))
        # Long crests may start outside the camp and still cover a tent.
        if abs(x-cx)<16+1.2*a and abs(y-cy)<7.5+1.2*b:
            continue
        mound(r.choice(("brush","bark","straw","ochre","olive","brush","olive")),
              x,y,.047,a,b,r.uniform(.24,1.84))
        if r.random()<.39:
            mound("straw",x+.7,y+.19,.071,1.46,1.68,r.uniform(.76,2.58),5)

    # Charred groves. Pyramidal snags and low-poly crowns keep the extra
    # silhouette detail affordable when looking down the entire six-block park.
    for _ in range(int(w*h/96)):
        x,y = r.uniform(-w*.455,w*.455),r.uniform(-h*.435,h*.435)
        if not free(x,y):
            continue
        for j in range(2):
            u,v = x+2*j,y+2.35*j
            if not free(u,v) or abs(u)>w/2-4.4 or abs(v)>h/2-4.4:
                continue
            z = r.uniform(5.4,14.5)*(1-.31*j)
            t = r.uniform(-1.2,1.2)
            for a,b,c,dx,dy,dz,rad in ((u,v,.02,t,.4,z,.55),
                                      (u+t*.43,v+.17,.43*z,2.01,-1,.43*z,.29),
                                      (u+t*.51,v+.2,.51*z,-1.9,1,.37*z,.26)):
                ring = [(a+rad*cos(k*tau/3),b+rad*sin(k*tau/3),c) for k in range(3)]
                p.mesh("bark",ring+[(a+dx,b+dy,c+dz)],[(0,1,3),(1,2,3),(2,0,3)])
            if r.random()<.71:
                crown(u+t,v+.4,z*.87,r.uniform(2.12,3.1))
                if not j:
                    crown(u+1.66,v-.8,z*.72,2.18)

    # Evacuation camp. One torn tent has only its steel ribs left.
    for a,b in (((cx,cy),(0,cy-1)),((cx,cy),(-.382*w,cy+2)),
                ((cx,cy),(cx+4,-.36*h)),((cx,cy),(-.18*w,-2))):
        p.beam("bone",(*a,.094),(*b,.094),2.45,.077)
    for i in (-1,0,1):
        for side in (-1,1):
            x,y = cx+i*9.5,cy+side*4.75
            mat = r.choice(("canvas","olive","oxblood","ochre"))
            for j in (-1,1):
                for u in (-3,3):
                    p.beam("steel",(x+u,y+2.44*j,.12),(x+u,y,4.71),.15)
                if i!=1 or side!=1:
                    p.box(mat,x,y+1.22*j,2.42,6.56,5.23,.15,(-j*62,0,0))
            p.box("rust",x,y,4.71,6.54,.16,.16)
            p.entry("camp",(x-4.8,y,.05),(x-3.24,y,.05),(x+1.2,y,.05))
            if i!=1 or side!=1:
                p.box("olive",x,y,.086,6.4,4.57,.065)
                for j in (-1,1):
                    p.box("wood",x,y+j*1.45,.23,2.68,.87,.25)
                    p.box("canvas",x,y+j*1.45,.44,2.62,.84,.18)
                    p.box("paper",x+.96,y+j*1.45,.58,.59,.68,.13)
                p.box("warm",x,y,4.53,.38,.31,.25)
    for dx in (-2,2):
        for dy in (-2,2):
            p.beam("rust",(cx+dx,cy+dy,0),(cx+.74*dx,cy+.74*dy,11),.36)
        p.beam("rust",(cx+dx,cy-2,1),(cx-dx,cy-1.5,10),.23)
    p.box("wood",cx,cy,11,5.7,5.7,.44)
    rooms.lookout(p,cx,cy)
    for i in range(7):
        p.box("wood",cx+14.66,cy-5+i*1.5,.63,2.4,1.24,1.26,(0,0,r.randrange(-7,7)))


def _park(p, w, h):
    # Cross streets end at the kerb. Reserve a continuous gravel cross through the park.
    w, h = w/p.s, h/p.s
    large = w*h > 4600
    p.box("olive" if large else "brush", 0, 0, .015, w-.4, h-.4, .07)
    width = 4.6 if large else 2.58
    p.box("gravel", 0, 0, .065, width, h-.27, .07)
    p.box("gravel", 0, 0, .063, w-.27, width, .063)
    if large:
        for side in (-1,1):
            p.box("gravel", side*w*.382, 0, .064, 3, h-.35, .065)
            p.box("gravel", 0, side*h*.36, .067, w-.35, 3, .074)
    _salt_ground(p,w,h,large)
    for side in (-1,1):
        for i in (-1,1):
            p.box("concrete_dark", w*.25*side, h*.466*i, .51, w*.28, .71, 1.02)
    p.box("ink", -w*.25, -h*.466-.4, .88, 8.07, .37, 1.29)
    title = "CENTRAL PARK" if p.district=="Midtown" and large else "PARK"
    p.sign("paper", title, -w*.25, -h*.466-.63, .88, .62)
    for _ in range(min(205, int(w*h/106)+6)):
        x, y = p.rng.uniform(-w*.39,w*.39), p.rng.uniform(-h*.36,h*.36)
        if abs(x)<width or abs(y)<width or (x>0 and y>0):
            continue
        if large and (abs(x)>.335*w or abs(y)>.321*h or
                      (abs(x+.21*w)<16 and abs(y+.19*h)<7.4)):
            continue
        r = p.rng.uniform(.86,2.06) if large else p.rng.uniform(.48,.9)
        top = (x+.31*r,y-.31*r,5.6*r)
        p.beam("bark", (x,y,.01), top, .38*r)
        for side in (-1,1):
            q = (x+side*1.68*r,y+p.rng.uniform(-1,1)*r,p.rng.uniform(4.4,6.41)*r)
            p.beam("bark", (x+.16*r,y-.16*r,2.9*r), q, .18*r)
            p.beam("bark", q, (q[0]+.3*side,q[1]+.22,q[2]+1.25*r), .11*r)
        if p.rng.random() < .32:
            p.box(p.rng.choice(("olive","straw","brush") if large else ("olive","straw","leaf")),
                  *top, 3*r, 2.7*r, 1.47*r, (8,13,35))
    if large:
        _wild_park(p,w,h)
        # Roofless arcade.
        for i in range(6):
            x = -w*.26+i*4
            p.tube("concrete", (x,10,0), (x,10,6 if i!=2 else 2.3), .69)
            if i in (0,3,4):
                p.box("ceramic", x+2, 10, 6.4, 4, 1.96, .92)
        _ruin(p, -w*.26+7, 8)


def build(d, rng, district, x, y, w, h, kind):
    """Construct one of the reserved civic lots in the road plan."""
    width, depth = {"airport": (180,108), "stadium": (84,68)}.get(kind, (36,28))
    scale = min(w/width, h/depth)
    if kind == "park":
        scale = min(1, scale)
    p = _Lot(d, rng, district, x, y, scale)
    if kind == "park":
        _park(p, w, h)
    elif kind in ("school", "hospital", "police", "shelter"):
        _public(p, kind)
    elif kind in ("water", "power", "waste"):
        _utility(p, kind)
    elif kind in ("station", "cityhall"):
        _civic(p, kind)
    else:
        {"airport": _airport, "stadium": _stadium, "depot": _depot,
         "market": _market, "theatre": _theatre, "fire": _fire}[kind](p)
