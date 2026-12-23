"""Ten street-level homes and live/work spaces, in ny_plan metres.

The caller builds the shell and selects the style. Keep furniture human-sized
even when a shop occupies an entire lot. Both wings open onto a 2.4 m aisle.
Stock labels, book spines and instrument faces use single outward-facing quads.
"""
from math import cos, sin, tau
from random import Random


class _Bay:
    """Local origin at floor level against the back of a bay. Front is -Y."""

    def __init__(self, d, x, y, side=0):
        self.d, self.x, self.y, self.side = d, x, y, side

    def at(self, x, y, z):
        if self.side:
            x,y = self.side*y, -self.side*x
        return self.x+x, self.y+y, .14+z

    def box(self, mat, x, y, z, w, depth, h, rot=(0, 0, 0)):
        angles = rot[0],rot[1],rot[2]-90*self.side
        self.d.block(mat, self.at(x, y, z), (w, depth, h), rot=angles)

    def beam(self, mat, a, b, width):
        self.d.beam(mat, self.at(*a), self.at(*b), width)

    def drum(self, mat, x, y, bottom, top, r):
        self.d.tube(mat, self.at(x,y,bottom), self.at(x,y,top), r, 10)

    def mesh(self, mat, points, faces):
        self.d.surface(mat, [self.at(*p) for p in points], faces)

    def panel(self, mat, x, y, z, w, h):
        self.mesh(mat, [(x+u*w, y, z+v*h) for u,v in
                  ((-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5))], [(0,1,2,3)])

    def mat(self, mat, x, y, z, w, depth):
        self.mesh(mat, [(x+u*w, y+v*depth, z) for u,v in
                  ((-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5))], [(0,1,2,3)])

    def dial(self, mat, x, y, z, r):
        ring = [(x+r*cos(tau*i/10), y, z+r*sin(tau*i/10)) for i in range(10)]
        self.mesh(mat, ring, [tuple(range(10))])

    def fitted(self, mat, x, z, w, depth, h):
        # The backing wall and the floor or worktop close the other two faces.
        self.mesh(mat, [(x+i*w, y, z+k*h) for k in (0,1) for i,y in
                  ((-.5,-depth),(.5,-depth),(.5,0),(-.5,0))],
                  [(0,1,5,4),(1,2,6,5),(3,0,4,7),(4,5,6,7)])


def _cot(p, x, y, z, blanket):
    p.box("wood", x,y,z+.25, 1.24,2.21,.18)
    p.box("canvas", x,y,z+.425, 1.18,2.11,.17)
    p.box(blanket, x,y-.39,z+.515, 1.23,1.39,.09)
    p.box("paper", x-.03,y+.72,z+.58, .87,.39,.14, (0,0,-7))


def _linen(p):
    # The sag in the drying line carries through into the cloth hems.
    for side, mat in ((-1,"olive"), (1,"canvas")):
        p.beam("rust", (side*1.62,0,2.46), (side*1.62,-.52,2.39), .055)
        p.beam("steel", (side*1.62,-.52,2.39), (0,-.77,2.16), .032)
        a,b = sorted((side*.12, side*1.28))
        cloth = []
        for i in range(5):
            x = a+(b-a)*i/4
            z = 2.16+.142*abs(x)
            y = -.77+.154*abs(x)
            cloth.extend(((x, y-.11*(i%2), z-(.82 if side>0 else 1.27)+.04*(i%3)),
                          (x, y, z)))
        faces = [(i,i+2,i+3,i+1) for i in range(0,8,2)]
        p.mesh(mat, cloth, faces+[f[::-1] for f in faces])


def _desk(p, y, mat="wood"):
    p.box(mat, 0,y,.81, 2.62,1.02,.12)
    for x in (-1.03,1.03):
        p.box("rust", x,y,.375, .16,.84,.75)


def _rations(p, goods):
    p.fitted("wood", 0,0, 3.22,.52,2.22)
    for i in range(4):
        z = .18+.49*i
        p.panel("soot", 0,-.531,z+.2, 3.04,.4)
        for k in range(5):
            if (i+3*k)%7 == 1:
                continue
            h = .19+.06*((2*i+k)%4)
            p.panel(goods[(3*k+i)%len(goods)], .585*(k-2),-.543,z+h/2, .5,h)
            if (i+k)%2:
                p.panel("paper", .585*(k-2),-.555,z+.09, .21,.072)
    p.box("brass", 0,-.56,1.116, 3.28,.13,.064)


def _laundry(p, q):
    p.fitted("steel", 0,0, 3.32,.98,1.51)
    for i in range(3):
        x = 1.09*(i-1)
        p.panel(("ceramic","concrete","painted")[i], x,-.989,.79, 1.03,1.33)
        p.dial("zinc", x,-1.005,.66,.426)
        p.dial("ink", x,-1.02,.66,.352)
        p.panel("dark", x,-1.006,1.28, .77,.17)
        p.panel("warm" if i==0 else "brass", x-.21,-1.02,1.28, .17,.07)
    p.box("patina", 0,-.47,1.56, 3.36,1.01,.11)
    _linen(q)
    _desk(q,-1.77)
    for k in range(3):
        q.box(("olive","paper","canvas")[k], -.69,-1.77,.94+.14*k, .8,.59,.14, (0,0,8-6*k))


def _market(p, q):
    _rations(p, ("oxblood","canvas","ochre","olive","wood"))
    # Slatted sorting bins and a salvaged cash register.
    for x,mat in ((-.86,"wood"),(.28,"olive")):
        p.box(mat, x,-2.31,.39, 1.09,.89,.78)
        p.mat("soot", x,-2.31,.794, .91,.7)
        for z in (.27,.63):
            p.panel("rust", x,-2.77,z, 1.09,.057)
    _desk(q,-1.78)
    q.box("painted", .52,-1.76,.99, .7,.55,.24)
    q.box("steel", .52,-1.63,1.21, .62,.19,.31, (-16,0,0))
    q.panel("frost", .52,-1.8,1.24, .42,.087)
    q.mat("paper", -.68,-1.81,.882, .5,.33)


def _pharmacy(p, q):
    _rations(p, ("paper","white","patina","concrete"))
    p.panel("oxblood", 0,-.031,2.57, .64,.64)
    for w,h,y in ((.48,.14,-.045),(.14,.48,-.054)):
        p.panel("paper", 0,y,2.57, w,h)
    # Folding triage bed, raised pillow, drip bag and its stand.
    q.box("olive", 0,-1.74,.74, 2.37,.92,.14)
    for x in (-.82,.82):
        q.box("zinc", x,-1.74,.34, .09,.79,.68)
    q.box("paper", .89,-1.74,.9, .48,.82,.18, (0,-11,0))
    q.box("steel", 1.31,-1.41,1.05, .051,.051,2.1)
    q.box("dark", 1.16,-1.41,2.12, .42,.07,.05)
    q.box("enamel", 1.04,-1.41,1.87, .2,.1,.45)
    q.beam("rubber", (1.04,-1.41,1.66), (.43,-1.62,.82), .028)


def _radio(p, q):
    p.fitted("wood", 0,0, 3.27,.96,.88)
    for x in (-.77,.77):
        p.box("dark", x,-.44,1.41, 1.47,.65,1.06)
        p.panel("ink", x-.12,-.78,1.41, .95,.8)
        for k in range(3):
            p.dial("brass" if k==1 else "zinc", x+.52,-.78,1.16+.25*k,.072)
        # One receiver still has a carrier signal, the other is fractured.
        values = (.2,.09,.25,-.22,.29,.04,.08) if x<0 else (.39,.04,-.05,-.34)
        points = [(x-.56+.88*i/(len(values)-1),-.79,1.37+v+dz)
                  for i,v in enumerate(values) for dz in (0,.035)]
        p.mesh("frost" if x<0 else "steel", points,
               [(i,i+2,i+3,i+1) for i in range(0,len(points)-2,2)])
        p.beam("steel", (x,-.43,1.91), (x*1.68,-.41,2.75), .045)
    _lockers(q, "painted")
    q.box("oxblood", -.74,-1.67,.36, 1.39,.74,.72, (0,0,9))


def _kitchen(p, q):
    p.fitted("steel", 0,0, 3.29,1,.95)
    p.panel("ink", -.54,-1.01,.42, 1.67,.54)
    for i in range(5):
        p.dial("brass", -1.23+.38*i,-1.019,.81,.07)
    p.drum("zinc", -.55,-.57,.95,1.44,.34)
    p.box("dark", -.55,-.57,1.38, 1,.11,.08)
    p.box("rust", 0,-.52,2.17, 3.28,1.07,.21)
    p.box("steel", 0,-.28,2.65, 1.36,.56,.78)
    _desk(q,-1.83)
    for y in (-1.02,-2.65):
        q.box("wood", 0,y,.23, 2.41,.48,.46)
    for x in (-.61,.61):
        q.drum("ceramic", x,-1.87,.87,.928,.19)


def _library(p, q):
    p.fitted("wood", 0,0, 3.18,.39,2.47)
    spines = ("olive","paper","oxblood","painted","brass","rust","concrete")
    for i in range(5):
        z = .14+.46*i
        p.panel("soot", 0,-.403,z+.199, 3.04,.4)
        for k in range(15):
            if (i+5*k)%11 in (5,6):
                continue
            h = .23+.026*((3*k+i)%7)
            p.panel(spines[(2*i+k)%7], .193*(k-7),-.414,z+h/2, .16,h)
    _desk(q,-1.64)
    for k in range(3):
        q.box(("paper","olive","paper")[k], -.22,-1.69,.899+.058*k, .42,.31,.058, (0,0,k*11))
    q.box("steel", .82,-1.49,1.13, .05,.05,.52)
    q.box("patina", .82,-1.49,1.39, .58,.24,.16)
    q.panel("warm", .82,-1.618,1.34, .52,.047)


def _lockers(p, mat):
    p.fitted(mat, 0,0, 3.24,.67,2.24)
    for i in range(5):
        x = .63*(i-2)
        if hasattr(p.d, "storage"):
            p.d.storage(p.at(x, -.71, 1.12), -90*p.side, "Locker")
        p.panel("ink", x-.29,-.681,1.12, .017,2.09)
        p.panel("brass", x+.17,-.69,1.17, .068,.18)
        for z in (1.86,1.94,2.02):
            p.panel("soot", x,-.69,z, .33,.031)


def _dorm(p, q):
    _lockers(p, "patina")
    _cot(q, 0,-1.47,0,"olive")
    _cot(q, 0,-1.47,1.34,"oxblood")
    for x in (-.59,.59):
        for y in (-.46,-2.48):
            q.box("rust", x,y,1.11, .083,.083,2.22)
    q.box("wood", 0,-2.48,1.04, 1.15,.07,.09)


# Centres of the three fronts modelled in ny_room_detail._lounge.
TV_DRAWERS = (-1.041, 0., 1.041)


def _lounge(p, q):
    p.fitted("wood", 0,0, 3.27,.69,.58)
    if hasattr(p.d, "storage"):
        for x in TV_DRAWERS:
            p.d.storage(p.at(x, -.81, .326), -90*p.side, "TV")
    p.box("dark", 0,-.38,1.23, 2.21,.39,1.3)
    p.panel("ink", 0,-.589,1.23, 2.02,1.1)
    for i in range(6):
        p.panel("frost" if i==3 else "steel", -.13+.06*i,-.6,.92+.112*i,
                1.61-.24*(i%4),.026)
    for x in (-1.36,1.36):
        p.box("rust", x,-.37,1.05, .43,.46,.94)
        p.dial("ink", x,-.61,.92,.17)
        p.dial("steel", x,-.61,1.31,.097)
    q.box("olive", 0,-.81,.24, 2.91,1.24,.48)
    q.box("olive", 0,-.27,.66, 2.9,.34,.86, (8,0,0))
    for side in (-1,1):
        q.box("canvas", side*1.28,-.85,.59, .35,1.27,.43)
        q.box("canvas", side*.55,-.91,.54, 1.05,.91,.15)
    q.mat("oxblood", 0,-2.22,.017, 3.32,2.39)
    q.box("wood", 0,-2.38,.22, 1.33,.74,.44)


def _nursery(p, q):
    for x in (-1.49,1.49):
        p.box("steel", x,-.61,1.28, .084,.95,2.56)
    for z in (.51,1.49):
        p.box("wood", 0,-.61,z, 3.09,1.06,.29)
        p.mat("soot", 0,-.61,z+.16, 2.76,.88)
        p.box("frost", 0,-.7,z+.81, 2.96,.08,.059)
        for i in range(7):
            x,y = .41*(i-3),-.51-.24*(i%2)
            # Paired folded, double-sided blades emerging from the nursery bed.
            p.mesh("leaf", [(x,y,z+.16),(x-.2,y,z+.39),(x-.1,y-.12,z+.45),
                   (x+.13,y+.09,z+.53),(x+.21,y-.1,z+.48)],
                   [(0,1,2),(0,2,1),(0,3,4),(0,4,3)])
    _desk(q,-1.41)
    q.drum("patina", -.61,-1.35,.87,1.65,.34)
    q.box("rust", .43,-1.52,1.04, .77,.49,.34)
    q.mat("gravel", .43,-1.52,1.221, .63,.36)


def _purifier(p, q):
    p.box("rust", 0,-.76,2.51, 2.8,.18,.17)
    for x in (-.79,.79):
        p.drum("painted" if x>0 else "patina", x,-.76,0,2.23,.64)
        p.box("zinc", x,-.76,2.36, .23,.22,.29)
        p.dial("ink", x,-1.41,1.48,.23)
        p.dial("paper", x,-1.425,1.48,.18)
        p.beam("oxblood", (x,-1.45,1.48), (x+.08,-1.45,1.59), .034)
        p.box("rust", x,-1.46,.79, .1,.39,.1)
    q.fitted("steel", 0,0, 3.16,.84,.87)
    for i in range(4):
        x = .72*(i-1.5)
        q.box("olive" if i==1 else "canvas", x,-.45,1.19, .54,.41,.64)
        q.box("painted", x+.13,-.45,1.56, .16,.19,.1)
        q.panel("patina", x,-.667,1.21, .3,.21)


_PLANS = (_laundry, _market, _pharmacy, _radio, _kitchen, _library,
          _dorm, _lounge, _nursery, _purifier)


def _partition(p, left, right, material):
    centre, width = (left+right)/2, right-left
    p.box("concrete", centre,.105,1.52, width,.21,3.04)
    p.panel(material, centre,-.009,2.58, width,.36)
    p.box("dark", 0,-.34,2.83, 3.4,.71,.17)
    p.panel("warm", -.27,-.704,2.81, 1.98,.085)
    # Stepped fracture breaking through the band at the jamb.
    p.mesh("fissure", [(x+off,-.022,z) for x,z,w in
           ((1.63,3.04,.074),(1.19,2.74,.11),(1.32,2.52,.12),(.98,2.06,.02))
           for off in (0,w)], [(i,i+2,i+3,i+1) for i in (0,2,4)])


def _breach(p, rng):
    # A scorched impact fan, hanging rebar and torn concrete.
    # A buckled steel shutter closes the opening behind the impact.
    p.box("concrete_dark", 0,.066,1.84, 3.02,.145,2.16)
    rim = [(1.3,.9),(.86,1.38),(1.25,2.47),(.49,2.02),(-.18,2.82),
           (-.31,1.96),(-1.21,2.4),(-.84,1.52),(-1.45,.98),(-.72,.86),
           (-1.31,.26),(-.38,.59),(.09,.11),(.32,.76),(1.05,.39)]
    fan = [(0,-.02,1.39)]+[(x,-.02,z) for x,z in rim]
    p.mesh("soot", fan, [(0,i+1,(i+1)%len(rim)+1) for i in range(len(rim))])
    for i in range(2):
        x = -.41+.34*i
        p.beam("rust", (x,-.02,1.71+.17*i), (x+.21,-.84,.37+.24*i), .063)
    for i in range(9):
        a = i*tau/9
        x,y = 1.12*cos(a),-1.27-.69*sin(a)
        w,h = rng.uniform(.29,.62),rng.uniform(.26,.47)
        p.mesh(("concrete_dark","shale","concrete")[i%3],
               [(x-w,y-h,0),(x+w,y-h,0),(x+.54*w,y+h,0),(x-w,y+h,0),
                (x+.28*w,y-.25*h,rng.uniform(.22,.87))],
               [(0,1,4),(1,2,4),(2,3,4),(3,0,4)])
    p.box("floor", 0,-1.32,.62, 2.73,1.1,.27, (-32,9,13))


def furnish(d, style, x, y, w, h, detail=None):
    """Fit a numbered layout to the inside of a south-facing street shell."""
    rng = Random(round(823*x+389*y))
    edge, back = w/2-.25, h/2-.24
    seat = min(4.56, (edge+1.43)*.5)
    handed = rng.choice((-1,1))
    material = ("patina","oxblood","ceramic","painted","olive",
                "wood","patina","brass","olive","painted")[style]
    # Across the entrance for a walk-up counter, or facing the aisle for
    # long rows of lockers, reading desks, and the TV opposite the sofa.
    facing = ((False,False), (True,False), (False,True), (False,False),
              (True,True), (False,True), (True,True), (True,True),
              (True,False), (False,True))[style]
    bays = []
    for index,side in enumerate((handed,-handed)):
        if facing[index]:
            depth = -back+min(4.46+.32*(back-5),6.4)
            if index and style!=7:
                depth += min(.94, max(0., back-5.5))
            anchor = _Bay(d, x+side*min(edge-.21,5.88),y+depth,side)
            left, right = -2.31,2.31
        else:
            depth = min(.24*back, -back+5.24+.24*(back-5)+1.43*index+.24*(style%3))
            anchor = _Bay(d, x+side*seat,y+depth)
            left,right = sorted((-1.76*side, side*min(edge-seat,5.04)))
        _partition(anchor, left, right, material)
        bays.append(anchor)
        if edge > 11:
            # Lost neighbouring unit on a double-wide parcel. The exposed
            # furniture sits against the outer wall, facing back into the room.
            wing = _Bay(d, x+side*edge,y-back*.42,side)
            if index:
                wing.box("wood", 0,.052,1.7, 3.26,.11,1.75)
                _lockers(wing, "rust")
                _breach(_Bay(d, x+side*edge,y+back*.54,side), rng)
            else:
                _breach(wing, rng)
                line = _Bay(d, x+side*edge,y+back*.54,side)
                line.box("rust", 0,.052,2.51, 3.42,.11,.27)
                _linen(line)
    _PLANS[style](*bays)
    home = _Bay(d, x-handed*seat,y+back)
    home.mat("olive", 0,-1.72,.012, 3.24,3.25)
    _cot(home, 0,-1.19,0,rng.choice(("olive","painted","oxblood")))
    for y0 in (-.21,-2.17):
        home.box("rust", 0,y0,.083, 1.06,.12,.166)
    home.fitted("wood", 1.16,0, .77,.79,.69)
    if hasattr(d, "storage"):
        d.storage(home.at(1.16, -.83, .427), -90*home.side, "Bedside")
    home.box("dark", 1.16,-.38,.88, .086,.086,.38)
    home.box("warm", 1.16,-.38,1.15, .31,.3,.21)
    home.panel("wood", -.1,-.01,1.09, 1.53,.97)
    home.panel("paper", -.1,-.02,1.09, 1.37,.8)
    for i in range(3):
        home.panel("patina" if i==0 else "rust", -.51+.39*i,-.032,1.02+.058*i, .29,.39)
    _breach(_Bay(d, x+handed*seat,y+back), rng)
    if detail is not None:
        import ny_room_detail
        ny_room_detail.decorate(detail,style,x,y,w,h,*bays,home)
