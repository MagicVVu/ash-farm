"""Walk-in street floors for the four Manhattan towers. Local city metres.

The original closed upper mass begins at 5 m and supplies the ceiling.
The freestanding equipment and piers leave walking loops around each exhibit.
"""
from math import cos, hypot, pi, sin, tau
from random import Random


NAMES = {"empire":"EMPIRE STATE", "chrysler":"CHRYSLER BUILDING",
         "wtc":"ONE WORLD TRADE", "flatiron":"FLATIRON"}


def _frontage(d, kind, x, front, span):
    # Three-dimensional stepped jambs. The former continuous strip of dark
    # glass and its mullions are entirely absent across the open throat.
    narrow = kind=="flatiron"
    trim = "zinc" if kind in ("wtc","chrysler") else "brass"
    half = 1.34 if narrow else 1.84
    width = span-half
    d.block("ink",(x,front,4.14),(span*2,.62,1.72))
    d.block("steel",(x,front-.7,3.3),(span*2+.31,1.94,.19))
    for z in (3.51,4.58,4.72):
        d.block(trim,(x,front-.34,z),(span*2,.11,.07))
    name = NAMES[kind]
    d.sign("paper",name,(x,front-.34,4.045),min(.57,2*span/(.86*len(name))))
    for side in (-1,1):
        u = x+side*(half+width/2)
        d.block("concrete_dark",(u,front,1.64),(width,.59,3.28))
        for j in range(4):
            v = x+side*(half+width*(.12+j*.24))
            d.block(trim,(v,front-.32,1.7),(.08,.21,3.25))
        d.block("dark",(u,front-.51,1.91),(.33,.25,1.15))
        d.block("warm",(u,front-.65,1.91),(.12,.07,.81))
        for z in (1.45,1.67,2.2,2.4):
            d.block(trim,(u,front-.695,z),(.35,.04,.042))
        d.block("warm",(x+side*.8,front-.94,3.19),(1.15,.15,.05))
        # Evacuation paint continues under the canopy into the building.
        for i in range(5):
            z = .113 if i<3 else .135
            d.strip("old_paint",(x+side*.96,front-1.67+.61*i,z),
                    (x+side*1.25,front-1.47+.61*i,z),.139)
        # Blown sand curls around the foot of the jamb and catches shell chips.
        depth = 1.47 if side==1 else 2.04
        points = [(x+side*t,front-s,z) for t,s,z in
                  ((half,.24,.108),(half+.27,depth*.56,.109),(half+.86,depth,.11),
                   (half+1.05,depth*.53,.107),(half+1.53,.71,.11),(half+1.31,.21,.109),
                   (half+.67,.32,.37))]
        d.surface("dune_sand",points,[(j,(j+side)%6,6) for j in range(6)])
    d.entry(kind, (x,front-2.4,.106), (x,front,.128), (x,front+7,.128))


def _spall(d, p, u, rng):
    # The struck side has a narrow puncture with crazing. On the far side
    # it opens into a much wider cone of fractured aggregate.
    ring = [(cos(j*pi/6)*rng.uniform(.32,.56),sin(j*pi/6)*rng.uniform(.19,.34))
            for j in range(12)]
    for side in (-1,1):
        scale = 1 if side==1 else 1.46
        for mat,f,depth in (("shale",1,.25),("soot",.78,.256),("fissure",.32,.262)):
            vertices = [p(u+x*scale*f,.57+z*scale*f,side*depth) for x,z in ring]
            vertices.append(p(u,.57,side*depth))
            d.surface(mat,vertices,[(j,(j+side)%12,12) for j in range(12)])
        for k in (-1,1):
            a = u+.62*k
            points = [p(t+offset,z,.267*side)
                      for t,z,w in ((u,.57,.055),(a,.46,.033),(a-.13*k,.27,.022),
                                    (a+.38*k,.15,.002)) for offset in (-w,w)]
            faces = [(i,i+1,i+3,i+2) for i in range(0,6,2)]
            d.surface("fissure",points,faces+[f[::-1] for f in faces])


def _windows(d, a, b, kind, rng, last):
    dx,dy = b[0]-a[0],b[1]-a[1]
    length = hypot(dx,dy)
    def p(s,z,out=0):
        return a[0]+(s*dx+out*dy)/length, a[1]+(s*dy-out*dx)/length, z

    skin = {"empire":"concrete","chrysler":"ceramic","wtc":"steel","flatiron":"sandstone"}[kind]
    trim = "zinc" if kind in ("wtc","chrysler") else "brass"
    for z,width,h,m in ((.52,.48,1.04,skin),(1.05,.68,.14,"concrete_dark"),
                        (4.57,.53,.86,skin),(4.15,.72,.11,trim),(3.49,.18,.11,trim)):
        d.beam(m,p(0,z),p(length,z),width,h)
    count = max(2,round(length/2.83))
    pitch = length/count
    impact = rng.randrange(count)
    # Adjoining runs share a corner pier. The final one meets the door.
    if last:
        d.beam(skin,p(length,.1),p(length,5),.59)
    for i in range(count):
        s = pitch*i
        d.beam(skin,p(s,.1),p(s,5),.59)
        # Metal splinters, torn glazing and the bent end of a snapped mullion.
        # Small chips stay embedded in the rail on both sides of the reveal.
        for j in range(3):
            v = s+.28+(pitch-.56)*j/3
            w = (pitch-.56)/3
            t = rng.uniform(.08,1.3 if i!=impact else .29)
            d.surface("blue" if j==1 else "steel",
                      [p(v,4.14),p(v+w*.57,4.14-t,.04),p(v+w,4.14)],
                      [(0,1,2),(2,1,0)])
        u = s+.5*pitch
        if i!=impact and hasattr(d,"lobby_light"):
            d.lobby_light(p,s,s+pitch,(i+impact)%3==0)
        if i==impact:
            _spall(d,p,u,rng)
            d.beam("rust",p(u,1.08),p(u-.4,2.13,.53),.089)
            d.beam("steel",p(u,4.12),p(u+.39,3.18,-.72),.085)
            for j in range(3):
                d.beam("rust",p(u-.66+.16*j,4.41,.26),
                       p(u-.39+.13*j,3.28+.21*j,.54),.046)
            d.surface("soot",[p(s+.19,4.9,.28),p(u,4.03,.28),p(u+.62,4.31,.28),
                              p(u+.91,5,.28)],[(0,1,2,3)])
            for k in range(7):
                size = rng.uniform(.16,.47)
                d.block("concrete_dark" if k%3 else "shale",
                        p(rng.uniform(s,s+pitch),.17,rng.uniform(-1.32,-.28)),
                        (.85*size,size,.56*size),rot=(18,k*19,61*k))
        elif (i+impact)%3==0:
            for j in range(3):
                d.beam("wood" if j!=1 else "rust",p(s,1.25+.78*j,.29),
                       p(s+pitch,2.35+.66*j,.29),.098,.28)
        else:
            d.beam(trim,p(u,1.08),p(u,4.12),.095)
            if kind=="wtc":
                d.beam("zinc",p(s,1.09,.24),p(s+pitch,4.15,.24),.125)


def _shell(d,kind,x,y,ring):
    # The Flatiron doorway is recessed behind its original curved cornice.
    narrow = kind=="flatiron"
    front = ring[0][1]
    span = x-ring[0][0] if narrow else 3.95 if kind=="wtc" else 3.42
    walls = ring[8:] if narrow else [(x+span,front)]+ring[1:]
    walls += [ring[0]] if narrow else [ring[0],(x-span,front)]
    rng = Random("lost glazing/"+kind)
    for a,b in zip(walls,walls[1:]):
        _windows(d,a,b,kind,rng,b==walls[-1])
    if narrow:
        for a,b in zip(ring[:8],ring[1:9]):
            d.beam("sandstone",(*a,4.82),(*b,4.82),.38,.35)
    floor = "shop_floor" if kind!="flatiron" else "wood"
    d.surface(floor,[(u,v,.128) for u,v in ring],[tuple(range(len(ring)))])
    _frontage(d,kind,x,front,span)
    # A strip light, cable tray and drops frame the actual interior fixture.
    v = y-{"empire":.4,"chrysler":2,"wtc":2,"flatiron":1}[kind]
    for j in (-1,1):
        u = x+j*1.25
        d.beam("steel",(u,v,4.96),(u,v,4.42),.046)
        d.beam("rust",(u,front+.13,4.83),(u,y+8,4.83),.15)
        d.beam("steel",(u+j*.19,front+.14,4.89),(u+j*.19,y+7.91,4.89),.064)
        for k in range(6):
            t = y-6.8+k*2.81
            d.block("steel",(u+j*.1,t,4.79),(.49,.072,.41))
    d.block("steel",(x,v,4.44),(3.17,.39,.16))
    d.block("warm",(x,v,4.34),(2.94,.28,.06))
    # Rubber insulation sagging off a torn ceiling tray in a side aisle.
    u = x+(-4.34 if narrow else -7.69)
    def end(k):
        return u,y+2+.73*k,4.96-1.94*sin(k*pi/8)
    for i in range(8):
        d.beam("rubber",end(i),end(i+1),.061)
    for i in range(16):
        u = x+rng.uniform(-2.2,2.2)
        v = y+rng.uniform(-3,4.8)
        d.block("paper" if i%3 else "canvas",(u,v,.148+i*.0006),(.23,.34,.009),
                rot=(0,0,rng.uniform(0,179)))


def _bench(d,x,y,finish):
    for i in (-1,1):
        d.block("dark",(x+1.29*i,y,.36),(.18,.64,.5))
    for j in range(5):
        d.block(finish,(x,y-.24+.12*j,.59),(3.12,.103,.092))
    for i in (-1,1):
        d.beam("rust",(x+1.29*i,y+.23,.46),(x+1.29*i,y+.39,1.29),.09)
    for i in range(3):
        d.block(finish,(x,y+.255+i*.035,.84+i*.175),(3.12,.093,.15),rot=(-10,0,0))


def _empire(d,x,y):
    # Bronze relief in a recessed limestone reredos. A miniature of the
    # stepped skyline sits in front of the radial sun, behind the relief desk.
    v = y+7.49
    d.block("concrete",(x,v+.43,2.53),(24.6,1.16,4.94))
    d.block("ink",(x,v-.22,2.47),(7.74,.32,4.93))
    for j in range(19):
        a = pi*j/18
        d.beam("brass",(x,v-.41,1.45),(x+3.65*cos(a),v-.41,1.45+3.23*sin(a)),.061)
    for i in range(-8,9):
        h = .51+(i*7%11)/12
        d.block("steel",(x+i*.42,v-.47,.58+h/2),(.37,.1,h))
    for j,(z,t,w) in enumerate(((.38,1.44,2.03),(1.44,1.83,1.62),(1.83,2.35,1.28),
                                (2.35,3.71,.83),(3.71,3.98,.58),(3.98,4.23,.32),(4.23,4.7,.082))):
        d.block("paper" if j<6 else "warm",(x,v-.59,(z+t)/2),(w,.174,t-z))
        if j<5:
            for k in range(-2,3):
                d.block("brass",(x+w*.156*k,v-.69,(z+t)/2),(.051,.05,t-z))
    # Brass compass inset in the floor, alternating long and short rays.
    for i in range(16):
        a = i*pi/8
        def xy(t,r):
            return x+r*cos(t),y+.45+r*sin(t),.136
        d.strip("brass",xy(a,2.34),xy(a+pi/8,2.34),.107)
        d.surface("ink" if i%2 else "brass",
                  [xy(a-pi/16,.57),xy(a,2.13 if i%2==0 else 1.3),xy(a+pi/16,.57)],
                  [(0,1,2)])
    for side in (-1,1):
        for j in range(2):
            u = x+side*(5.69+j*3.82)
            d.block("ink",(u,v-.24,1.76),(2.69,.29,3.43))
            for k in (-1,1):
                d.block("brass",(u+k*1.26,v-.41,1.73),(.16,.21,3.43))
                d.block("steel",(u+k*.58,v-.39,1.63),(1.12,.12,3.02))
            d.block("brass",(u,v-.4,3.34),(2.69,.18,.21))
            d.sign("paper",str(1+j+(2 if side==1 else 0)).zfill(2),(u,v-.52,3.23),.24)
            if side==1 and j==0:
                for k in (-1,1):
                    d.beam("wood",(u-1.19,v-.61,1.67+k*.86),(u+1.19,v-.61,1.67-k*.86),.13,.22)
            else:
                d.block("warm",(u,v-.19,3.83),(.39,.16,.091))
        for i in range(3):
            u,t = x+side*4.78,y-6.45+i*5.31
            for z,w,h,m in ((.51,1.43,.76,"concrete_dark"),(2.55,1.1,3.44,"ceramic"),
                             (4.29,1.31,.24,"brass"),(4.48,1.65,.19,"concrete"),
                             (4.78,1.97,.41,"concrete_dark")):
                d.block(m,(u,t,z),(w,w,h))
            for k in range(-2,3):
                d.block("brass",(u+k*.181,t-.573,2.55),(.048,.068,3.34))
            d.block("warm",(u-side*.61,t,2.59),(.14,.23,1.59))
            _bench(d,x+side*9,t,"wood")
        d.block("brass",(x+side*3.05,y-1,.135),(.103,16,.01))
    d.block("wood",(x,y+4.62,.71),(6.06,1,1.17))
    d.block("concrete",(x,y+4.62,1.33),(6.35,1.23,.12))
    d.block("ink",(x,y+4.09,.79),(4.87,.09,.74))
    d.sign("old_paint","EVAC   /   MOORING  102",(x,y+4.03,.78),.235)
    for i in (-2,-1,1):
        d.block("canvas",(x+i,y+4.66,1.49),(.42,.31,.21),rot=(0,0,i*14))
        d.block("paper",(x+i,y+4.66,1.6),(.3,.27,.027),rot=(0,0,i*14))
    d.block("dark",(x+2,y+4.61,1.64),(.75,.46,.49))
    for k in range(2):
        d.beam("steel",(x+2,y+4.65,1.82),(x+2.51-k,y+4.65,2.39),.031)
    for k in range(7):
        d.block("brass",(x+1.73+.047*k,y+4.37,1.64),(.022,.02,.35))
    d.block("warm",(x+2.16,y+4.37,1.74),(.23,.02,.054))


def _roadster(d,x,y):
    # Last patrol coupe. The back axle rests on a jack, one rim has lost
    # its tyre, the engine bay is open and the radiator is still attached.
    d.block("dark",(x,y,.58),(4.96,1.69,.37))
    d.block("oxblood",(x-.84,y,1.02),(3.4,1.8,.56),bevel=.12)
    for side in (-1,1):
        v = y+side*.94
        d.block("rust",(x-.32,v,.61),(5.12,.16,.16))
        for k in (-1,1):
            u = x+1.77*k
            flat = side==-1 and k==-1
            if flat:
                d.block("yellow",(u,y-.72,.34),(.41,.61,.42))
            else:
                d.tube("rubber",(u,v-side*.23,.67),(u,v+side*.134,.67),.522,16)
            d.tube("rust" if flat else "steel",(u,v,.67),(u,v+side*.154,.67),.344,14)
            d.tube("zinc",(u,v+side*.151,.67),(u,v+side*.18,.67),.129,12)
            for j in range(7):
                a = j*tau/7
                d.beam("ink",(u+.14*cos(a),v+side*.16,.67+.14*sin(a)),
                       (u+.28*cos(a),v+side*.16,.67+.28*sin(a)),.061)
            for j in range(6):
                def edge(n):
                    a = .31+n*(pi-.62)/6
                    return u+.68*cos(a),v,.67+.68*sin(a)
                d.beam("oxblood" if k<0 else "rust",edge(j),edge(j+1),.46,.118)
        # Bare cabin bows, bent windscreen frame and punctured rain roof.
        d.beam("steel",(x-1.86,v,1.27),(x-1.23,y+.69*side,2.03),.129)
        d.beam("zinc",(x+.64,v,1.17),(x-.04,y+.69*side,2.03),.093)
        d.block("brass",(x-.54,v,1.11),(.32,.069,.051))
        d.block("ink",(x+2.46,y+.72*side,1.06),(.33,.34,.58))
        d.tube("warm" if side>0 else "zinc",(x+2.6,y+.72*side,1.17),
               (x+2.71,y+.72*side,1.17),.125,10)
        d.block("olive",(x-.9,y+side*.42,1.58),(.22,.65,.56),rot=(0,-9,0),bevel=.07)
    d.block("oxblood",(x-.61,y,2.04),(1.58,1.67,.136),rot=(0,-3,0),bevel=.047)
    d.block("dark",(x+2.51,y,1.03),(.16,1.04,.97))
    for i in range(-5,6):
        d.block("zinc",(x+2.6,y+.091*i,1.04),(.038,.026,.84))
    d.block("rust",(x+1.62,y,1.04),(1.21,1.13,.63))
    for i in range(6):
        u = x+1.16+i*.18
        d.tube("dark",(u,y-.57,.88),(u,y-.34,1.57),.082)
        d.beam("zinc",(u,y-.34,1.57),(u,y+.35,1.57),.13)
    d.block("rust",(x+1.14,y,2.03),(1.52,1.64,.079),rot=(0,-65,0))
    d.block("steel",(x+2.62,y,.53),(.21,1.95,.15))


def _chrysler(d,x,y):
    # A repair bay built below the chrome fan vaults of the motor gallery.
    for k in range(3):
        v = y-5.95+k*5.93
        d.block("rust",(x,v,4.72),(21.43,.5,.39))
        for side in (-1,1):
            u = x+side*6.71
            d.block("oxblood",(u,v,2.53),(1.11,.77,4.94))
            for j in range(5):
                t = (j-2)*.198
                d.block("brass" if j%2 else "steel",(u+t,v-.45,1.58),(.093,.15,3))
                d.beam("zinc",(u+t,v-.45,3.06),(u+t*5,v-.45,4.83),.096)
                if not j%2:
                    d.beam("warm",(u+t,v-.45,3.06),(u+t*5,v-.45,4.83),.036,.15)
            d.block("dark",(u,v,3.03),(1.42,1.13,.21))
            d.block("concrete_dark",(u,v,.42),(1.65,1.36,.58))
    v = y+7.12
    d.block("dark",(x,v,2.5),(11.7,.78,4.95))
    for j in range(17):
        a,b = j*pi/17,(j+1)*pi/17
        def ray(t,f):
            return x+5.64*cos(t)*f,v-.43,.42+4.32*sin(t)*f
        d.surface("zinc" if j%2 else "steel",[ray(a,1),ray(b,1),ray((a+b)/2,.18)],[(0,1,2)])
        for f in (1,.76):
            d.beam("brass",ray(a,f),ray(b,f),.081)
    d.block("oxblood",(x,v-.55,3.31),(5.73,.11,.71))
    d.sign("paper","MOTOR   POOL",(x,v-.63,3.3),.46)
    _roadster(d,x,y+1.36)
    for side in (-1,1):
        u = x+side*3.79
        d.block("rust",(u,y+1.32,2.29),(.41,.75,4.32))
        d.block("steel",(u,y+1.32,.36),(.95,1.35,.46))
        d.block("yellow",(u,y+1.32,2.29),(.49,.8,.52))
        d.strip("old_paint",(u,y-1.1,.137),(u,y+3.52,.137),.14)
        # Pairs of oil drums, tyre racks and open tool trolleys flank the bay.
        for j in range(4):
            u = x+side*(8.92+1.72*(j%2))
            v = y+2.46+(j//2)*3.13
            for i in range(3):
                d.tube("rubber",(u,v,.13+i*.34),(u,v,.45+i*.34),.54,14)
            d.tube("steel",(u,v,1.14),(u,v,1.16),.3,12)
        for j in range(3):
            u = x+side*(9.31+j)
            d.tube("painted",(u,y-3,.13),(u,y-3,1.17),.42,10)
            for t in (.34,.81,1.15):
                d.tube("rust",(u,y-3,t),(u,y-3,t+.052),.438,10)
        u,v = x+side*4.8,y-2.48
        d.block("oxblood",(u,v,.71),(1.48,.83,1.06),bevel=.041)
        for j in range(5):
            d.block("zinc",(u,v-.43,.42+j*.159),(.84,.09,.047))
        d.block("steel",(u,v,1.27),(1.56,.89,.11))
        for i in range(4):
            d.tube("brass",(u-.49+i*.21,v,1.32),(u-.49+i*.21,v,1.41+.065*i),.073)
    d.block("yellow",(x,y+1.32,4.39),(8.62,.54,.35))
    d.block("steel",(x+1.87,y+1.32,4.11),(.81,.76,.51))
    for k in (-1,1):
        d.beam("dark",(x+1.87+k*.24,y+1.32,4),(x+1.87,y+1.32,2.53),.031)
    d.tube("rust",(x+1.87,y+1.21,2.45),(x+1.87,y+1.43,2.45),.19,10)


def _trade(d,x,y):
    # A triage station in the old communications exchange. A physical
    # city model sits above the plotting table under an eight-sided antenna.
    v = y+1.23
    for z,t,r,m in ((.12,.34,2.69,"steel"),(.33,.92,1.89,"painted"),
                    (.85,1.01,2.55,"zinc"),(1.01,1.06,2.44,"ink")):
        d.tube(m,(x,v,z),(x,v,t),r,8)
    rng = Random(1776)
    for i in range(-4,5):
        u = x+i*.39
        d.strip("steel",(u,v-.96,1.068),(u,v+.96,1.068),.017)
        for j in range(-2,3):
            h = rng.uniform(.18,.6)
            if (j-i)%4==1:
                d.block("frost",(u,v+j*.4,1.11),(.12,.12,.1))
                continue
            if i==j==0:
                h = 1.29
                d.tube("warm",(x,v,2.28),(x,v,2.72),.021)
            d.block("ceramic" if j%2 else "zinc",(u,v+j*.4,1.06+h/2),(.23,.26,h))
    for i in range(8):
        a,b = i*tau/8,(i+1)*tau/8
        def at(t,r,z):
            return x+r*cos(t),v+r*sin(t),z
        d.beam("steel",at(a,2.63,3.66),at(b,2.63,3.66),.24)
        d.beam("frost" if i!=6 else "soot",at(a,2.63,3.49),at(b,2.63,3.49),.112)
        d.beam("zinc",at(a,2.63,3.66),at(a,.91,4.96),.11)
        d.beam("zinc",at(b,2.63,3.66),at(a,.91,4.96),.078)
        d.beam("frost" if i%3 else "signal",at(a,2.56,.98),at(b,2.56,.98),.041)
    # The facets of the upper tower are repeated at the foot of the trusses.
    for side in (-1,1):
        for j in range(3):
            u,t = x+side*7.37,y-6+j*5.57
            for k in (-1,1):
                d.beam("steel",(u,t,.12),(u,t+k*2.41,4.99),.45,.65)
                d.beam("zinc",(u-side*.25,t,.56),(u-side*.25,t+k*2.04,4.94),.084)
            d.block("concrete_dark",(u,t,.6),(1.45,1.7,.97))
        for j in range(3):
            u,t = x+side*(4.97+j*1.53),y+7.72
            d.block("steel",(u,t,1.89),(1.4,.94,3.53))
            d.block("ink",(u,t-.48,1.87),(1.17,.058,3.23))
            for k in range(8):
                z = .42+.38*k
                d.block("dark",(u,t-.52,z),(1.06,.08,.28))
                d.block("frost" if rng.random()<.34 else "rust",(u-.29,t-.57,z),(.37,.03,.047))
                d.block("amber_arc" if k%3 else "zinc",(u+.4,t-.57,z),(.074,.03,.063))
        # Cable looms to the relay racks pass overhead.
        for j in (0,1):
            u = x+side*(5.11+j*1.41)
            d.beam("rubber",(u,y+7.7,3.48),(u,y+6.41,4.07),.16)
            d.beam("rubber",(u,y+6.41,4.07),(x+side*1.74,v+1.74,3.68),.16)
        # Splayed consoles on shock mounts.
        for j in range(2):
            u,t = x+side*5.2,y-2.11+3.13*j
            d.block("dark",(u,t,.59),(.84,2.48,.94))
            d.block("steel",(u,t,1.11),(1.46,2.65,.17))
            d.block("zinc",(u+.43*side,t,1.54),(.24,2.41,1.03),rot=(0,19*side,0))
            d.block("ink",(u+.289*side,t,1.61),(.046,2.29,.82),rot=(0,19*side,0))
            for i in range(6):
                d.block("signal" if i==1 else "frost",(u-.38*side,t-1+i*.39,1.21),(.15,.14,.043))
    d.block("steel",(x,y+7.7,2.48),(8.46,.82,4.72))
    d.block("ink",(x,y+7.23,2.62),(7.96,.19,3.63))
    d.sign("paper","WTC   /   RELAY  01",(x,y+7.09,3.86),.49)
    for i in range(-15,16):
        h = rng.uniform(.025,.86)
        d.block("amber_arc" if i in (-7,11) else "patina",(x+i*.236,y+7.1,2.23),(.099,.11,2*h))
    d.block("frost",(x,y+7.02,2.23),(7.62,.047,.029))


def _flatiron(d,x,y):
    # The triangular newsroom was still running off dispatches when the
    # presses stopped. A torn web of paper connects the offset cylinders.
    u,v = x+1.63,y+2.59
    d.block("dark",(u,v,.31),(3.54,3.48,.36))
    for side in (-1,1):
        t = u+side*1.31
        d.block("patina",(t,v,1.27),(.31,3.06,1.68))
        d.block("steel",(t,v,2.11),(.39,3.16,.14))
        d.beam("rust",(t,v+.74,2.09),(t,v+.74,3.04),.24)
        d.beam("patina",(t,v-.81,2.1),(t,v+.74,3),.19)
        for j in range(3):
            r = v-1.01+1.04*j
            d.tube("brass",(t,r,1.16),(t+.24*side,r,1.16),.38,14)
            d.tube("steel",(t+.24*side,r,1.16),(t+.29*side,r,1.16),.15,10)
    for dy,z,r,m in ((.73,2.93,.41,"paper"),(-.63,2.05,.33,"rubber"),(-1,1.18,.45,"brass"),
                     (-1.21,.73,.19,"rubber")):
        d.tube(m,(u-1.28,v+dy,z),(u+1.28,v+dy,z),r,16)
        d.tube("zinc",(u-1.57,v+dy,z),(u+1.55,v+dy,z),.104,10)
    d.beam("paper",(u,v+.47,3.23),(u,v-.87,2.28),2.01,.032)
    d.beam("paper",(u,v-.87,2.28),(u,v-1.51,2.21),2.01,.032)
    d.beam("paper",(u,v-1.51,2.21),(u,v-1.51,.86),2.01,.032)
    d.beam("paper",(u,v-1.51,.86),(u,v-1.77,.76),1.95,.032)
    d.beam("steel",(u,v-1.47,.64),(u,v-2.62,.83),2.18,.11)
    d.block("paper",(u,v-2.1,.824),(1.94,.91,.087),rot=(-9,0,0))
    d.sign("ink","LAST   EDITION",(u,v-1.54,2.01),.173)
    for side in (-1,1):
        for j in range(6):
            t = u+side*(.11+.065*(j%3))
            d.beam("ink",(t,v-1.534,1.78-.15*j),
                   (u+.87*side,v-1.534,1.78-.15*j),.028)
    # The handwheel reaches past the belt guard into the left working aisle.
    for i in range(12):
        def rim(k):
            return u-1.69,v-.97+.62*cos(k*pi/6),1.16+.62*sin(k*pi/6)
        d.beam("rust",rim(i),rim(i+1),.083)
        if not i%2:
            d.beam("steel",rim(i),(u-1.69,v-.97,1.16),.049)
    d.tube("steel",(u-1.77,v-.97,1.16),(u-1.34,v-.97,1.16),.093)
    # Printing stock, type drawers and the back issue board.
    for i in range(5):
        u,v = x+5.42+(i%2)*1.34,y+4.07+(i//2)*1.37
        d.tube("paper" if i!=2 else "canvas",(u,v,.13),(u,v,1.69),.62,16)
        d.tube("ink",(u,v,1.68),(u,v,1.71),.12,10)
        d.tube("rust",(u,v,.78),(u,v,.85),.625,16)
    for j in range(3):
        u,v = x-4.62-j*1.52,y+2+j*3.21
        d.block("wood",(u,v,1.14),(2.8,1.07,2.04))
        for k in range(3):
            for i in range(6):
                t = v-.61-.088*((j*5+i*7+k*3)%5==1)
                if hasattr(d, "storage"):
                    d.storage((u-.89+.89*k, t-.213, .37+.31*i), 0, "Press")
                d.block("rust" if i==4 else "wood",(u-.89+.89*k,t,.37+.31*i),(.83,.28,.276))
                d.block("brass",(u-.89+.89*k,t-.16,.37+.31*i),(.27,.066,.066))
    u,v = x,y+8.87
    d.block("wood",(u,v,2.35),(8.7,.45,4.48))
    d.block("oxblood",(u,v-.28,3.76),(8.18,.16,.92))
    d.sign("paper","THE   FLATIRON   PRESS",(u,v-.39,3.76),.48)
    rng = Random(23)
    for j in range(18):
        t,z = u-3.53+(j%9)*.87,1.46+j//9*1.07
        d.block("paper" if j%5 else "canvas",(t,v-.29,z),(.73,.07,.93),
                rot=(0,rng.uniform(-9,9),0))
        d.block("ink",(t,v-.34,z+.29),(.61,.029,.072))
        for i in range(6):
            w = rng.uniform(.39,.58)
            d.block("grease",(t-.29+w*.5,v-.34,z+.17-.09*i),(w,.029,.027))
    _bench(d,x-2.01,y+6.93,"wood")
    _bench(d,x+1.97,y+6.93,"wood")
    # Green reading lamps over the sorting tables.
    for side in (-1,1):
        t,v = x+side*3.64,y+4.48
        d.block("wood",(t,v,1.03),(1.17,1.76,.11))
        for k in (-1,1):
            d.block("rust",(t,v+.64*k,.57),(.81,.088,.89))
        d.beam("brass",(t,v,1.04),(t,v,1.66),.059)
        d.block("patina",(t,v,1.67),(.53,.23,.2),bevel=.061)
        d.block("warm",(t,v,1.566),(.46,.19,.042))


def build(d,kind,x,y,ring):
    _shell(d,kind,x,y,ring)
    {"empire":_empire, "chrysler":_chrysler, "wtc":_trade, "flatiron":_flatiron}[kind](d,x,y)
