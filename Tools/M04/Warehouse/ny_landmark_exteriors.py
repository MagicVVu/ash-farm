"""New York landmark reliefs in the local frames of ny_landmarks and ny_blocks.

All dimensions use the compressed city scale. Keep the silhouettes on the
district meshes and the ornamental work on the non-colliding detail tiles.
"""
from math import cos, pi, sin, tau

from ny_landmarks import _rect, _sheet, _wall


def _sides(ring):
    for i, a in enumerate(ring):
        yield _wall(a, ring[(i+1) % len(ring)])


def _boss(d, p, u, z, r, depth, mat, count=12):
    d.surface(mat, [p(u+r*cos(i*tau/count), z+r*sin(i*tau/count), depth)
                    for i in range(count)], [tuple(range(count))])


def _empire(d, x, y):
    # Fifth Avenue's tall recessed grille, stepped jambs and a faceted fan
    # over the surviving evacuation canopy. The existing lettering ends at 4.72.
    p, _ = _wall((x, y-9.5), (x+1, y-9.5))
    d.block("ink", p(0, 7.14, .33), (6.74, .4, 4.52))
    for i in (-1, 1):
        for k in range(3):
            u = i*(3.25+k*.34)
            top = 10.35-.43*k
            d.block("ceramic", p(u, (4.74+top)/2, .43-.087*k),
                    (.33, .62, top-4.74))
            _sheet(d, "brass", p, u-.057, u+.057, 5.08, top-.22, .755-.087*k)
    for j in range(-8, 9):
        u = j*.36
        _sheet(d, "steel" if j % 3 else "zinc", p, u-.048, u+.048, 5, 9.33, .555)
    for z in (5.14, 5.4, 6.95, 8.9, 9.29):
        d.beam("zinc", p(-3.19, z, .59), p(3.19, z, .59), .12, .081)
    for i in range(-7, 8):
        u = i*.39
        h = 9.57-.037*i*i
        d.surface("brass" if i % 2 else "paper",
                  [p(.24*u, 7.05, .66), p(u+.15, h, .65), p(u-.15, h, .65)],
                  [(0, 1, 2)])
    for j in range(-3, 4):
        h = 8.44-.41*abs(j)
        d.block("brass", p(.223*j, (6.64+h)/2, .687), (.19, .11, h-6.64))
    d.beam("brass", p(0, 8.42, .69), p(0, 9.02, .69), .055)

    # Fenced open-air observation deck at the first high setback. The upper
    # bars lean back towards the building; a few are torn off at their knees.
    for side, (edge, w) in enumerate(_sides(_rect(x, y, 19.12, 13.84))):
        n = round(w/.56)
        d.beam("concrete", edge(0,111.28), edge(w,111.28), .38, .47)
        for z, off in ((111.58, 0), (112.54, 0), (113.19, -.34)):
            d.beam("steel", edge(0,z,off), edge(w,z,off), .086)
        for j in range(n):
            u = w*j/n
            d.beam("dark", edge(u,111.45), edge(u,112.54), .064)
            if (j+side*5) % 27 != 8:
                d.beam("zinc", edge(u,112.54), edge(u,113.19,-.34), .066)
        for j in range(1,4):
            u = w*j/4
            d.beam("steel", edge(u,111,-.44), edge(u,112.17,-.44), .122)
            d.tube("zinc", edge(u,112.19,-.64), edge(u,112.24,-.11), .205)
    # Ribbed lantern and circular galleries around the mooring mast.
    for z, r in ((137,3.4), (146.86,2.65), (149.02,2.54), (152,2.03)):
        d.tube("steel", (x,y,z), (x,y,z+.11), r, 24)
        for j in range(24):
            u,v = x+(r-.08)*cos(j*tau/24), y+(r-.08)*sin(j*tau/24)
            d.beam("zinc", (u,v,z), (u,v,z+.78), .07)
            d.beam("zinc", (u,v,z+.78),
                   (x+(r-.08)*cos((j+1)*tau/24), y+(r-.08)*sin((j+1)*tau/24), z+.78), .076)


def _chrysler(d, x, y):
    # Tall dark granite portal, metal fan and stepped transom.
    p, _ = _wall((x,y-9.5), (x+1,y-9.5))
    for k, mat in enumerate(("dark", "zinc", "ink", "steel", "ink")):
        w = 4.35-.21*k
        top = 11.87-.21*k
        bottom = 4.8+.028*k
        d.block(mat, p(0,(top+bottom)/2,.36+.048*k), (2*w,.25,top-bottom))
    for i in range(-7,8):
        u = i*.47
        z = 9.96-.046*i*i
        d.beam("zinc", p(u,4.84,.71), p(u,z,.71), .087)
        d.beam("enamel", p(0,6.87,.775), p(u,10.79,.775), .066)
    for i in (-1,1):
        for k in range(5):
            d.beam("zinc", p(i*.42,6.16+.23*k,.82),
                   p(i*(1.32+.47*k),6.24+.36*k,.82), .11,.148)
    d.tube("zinc",p(0,6.69,.59),p(0,6.69,.92),.83,24)
    _boss(d,p,0,6.69,.68,.94,"ink",24)
    _boss(d,p,0,6.69,.53,.96,"steel",24)

    # Machine-age masonry frieze. Each wheel has a separate steel hubcap.
    for edge, w in _sides(_rect(x,y,20,16.5)):
        n = 4 if w>18 else 3
        pitch = w/n
        _sheet(d,"ceramic",edge,0,w,38.73,40.63,.43)
        for z in (38.73,40.63):
            d.beam("steel",edge(0,z,.33),edge(w,z,.33),.47,.105)
        for j in range(n):
            u = (j+.5)*pitch
            for k in range(3):
                z = 39.03+.37*k
                _sheet(d,"concrete_dark",edge,u-pitch*.5,u+1.89,z,z+.139,.46)
            pts = [edge(u+a,z,.49) for a,z in
                   ((-1.85,39.23),(1.99,39.23),(1.82,39.79),(.37,39.91),
                    (-.2,40.34),(-.94,40.34),(-1.18,39.88))]
            d.surface("dark",pts,[(0,1,2,3,6),(3,4,5,6)])
            for c in (u-1.16,u+1.18):
                for mat,r,t in (("ink",.48,.515),("zinc",.34,.54),("white",.13,.555)):
                    _boss(d,edge,c,39.33,r,t,mat)
    # Winged radiator ornaments below the eagles on all four corners.
    for sx in (-1,1):
        for sy in (-1,1):
            def pt(u,v,z):
                return x+sx*(9.95+u-v), y+sy*(8.21+u+v), z
            d.tube("steel",pt(0,0,39.72),pt(1.45,0,40.52),.495,12)
            for j in range(4):
                t = 40.02+.238*j
                for s in (-1,1):
                    d.beam("zinc" if j%2 else "white",pt(.86,0,t),
                           pt(-.59,s*(1.08+.39*j),t+.33),.28,.206)
    # Folded bright-metal ribs run up the seven graduated sunbursts.
    for k in range(7):
        r = 6.95-.76*k
        z = 103+k*4.73
        n = 13-k
        for edge,w in _sides(_rect(x,y,2*r,2*r)):
            for i in range(1,n):
                a = i*pi/n
                def ray(t,u,depth):
                    return edge(w/2+t*r*cos(a)+u, z+1.29*t*r*sin(a), depth)
                d.surface("enamel" if i%2 else "zinc",
                          [ray(.05,0,.1),ray(.49,.085,.1),ray(.49,-.085,.1)],
                          [(0,1,2)])
    for z, r in ((135,1.36),(139,.91),(143,.6),(147,.38)):
        d.tube("steel",(x,y,z),(x,y,z+.24),r,16)


def _trade(d, x, y):
    # Hinged fins on the mechanical podium. Alternating inclinations within
    # each panel group produce a shallow ripple even on the unlit elevations.
    for side,(p,w) in enumerate(_sides(_rect(x,y,19.3,19.3))):
        for i in range(40):
            u = (i+.5)*w/40
            for j in range(4):
                h = 6+3*j
                wave = sin(tau*(i/20+j/8))
                if side == 0 and 13 <= i < 27 and j == 0:
                    continue
                if side == 3 and i in (24,25) and j == 2:
                    continue
                delta = .17*wave
                d.surface("blue" if wave<-.29 else "zinc" if wave<.34 else "steel",
                          [p(u-.14,h+.053,.225),p(u+.123,h+.053,.225),
                           p(u+.123,h+2.947,.225),p(u-.14,h+2.947,.225),
                           p(u+delta,h+.053,.685),p(u+delta,h+2.947,.685)],
                          [(0,4,5,3),(4,1,2,5),(0,1,4),(3,5,2)])
        # Perforated louver bands and parapet reveal.
        for j in range(5):
            h = 5.08+.186*j
            d.beam("zinc" if j==0 else "steel",p(0,h,.41),p(w,h,.41),.365,.094)
        for h in (18.09,18.43):
            d.beam("enamel",p(.056,h,.15),p(w-.056,h,.15),.41,.12)
    # Three circular communications platforms around the foot of the spire.
    for n,(z,r) in enumerate(((138,5.53),(140,4.76),(142,3.92))):
        def pt(i,h,off=0):
            a = tau*i/24
            return x+(r+off)*cos(a), y+(r+off)*sin(a), z+h
        for i in range(24):
            d.beam("zinc",pt(i,.29),pt(i,1.26),.085)
            d.beam("zinc",pt(i,1.26),pt(i+1,1.26),.094)
            d.beam("dark",pt(i,.36),pt(i+1,1.23),.076)
            if (i+2*n)%6 == 1:
                d.tube("white",pt(i,.83,-.11),pt(i,.84,.32),.419,12)


def _flatiron(d, x, y):
    # Same rounded nose and converging façades as the principal mesh.
    ring = [(x+2.43*sin(i*pi/12),y-6.84-2.43*cos(i*pi/12))
            for i in range(-4,5)]+[(x+11.68,y+10.82),(x-11.68,y+10.82)]
    for side,(p,w) in enumerate(_sides(ring)):
        n = max(1,round(w/1.48))
        bay = w/n
        # Return both ledges around the bend rather than leaving open joints.
        extra = .078 if side < 8 else .18
        for z in (11.21,38.18,43.19,48.23):
            d.beam("sandstone",p(-extra,z,.28),p(w+extra,z,.28),.437,.35)
            d.beam("paper",p(-extra,z-.17,.325),p(w+extra,z-.17,.325),.498,.076)
            for j in range(n):
                u = (j+.5)*bay
                _boss(d,p,u,z,.149,.521,"ceramic",10)
                _boss(d,p,u,z,.079,.537,"concrete_dark",8)
        if side<8:
            continue
        # Fluted pilasters, capitals, paired brackets and a deeper arch reveal.
        for j in range(0,n,3):
            u = j*bay
            for bottom,top in ((5.11,10.97),(39.13,42.98),(44.16,48.03)):
                d.tube("ceramic",p(u,bottom,.338),p(u,top,.338),.219,12)
                for i in (-1,0,1):
                    _sheet(d,"floor",p,u+.096*i-.021,u+.096*i+.021,
                           bottom,top,.574-.021*abs(i))
                for h in (bottom+.09,top-.18):
                    d.beam("paper",p(u-.343,h,.346),p(u+.343,h,.346),.602,.213)
            for off in (-.19,.19):
                d.beam("ceramic",p(u+off,48.44,.39),p(u+off,49.1,.929),.175,.228)
        for j in range(n):
            u = (j+.5)*bay
            d.beam("paper",p(u,48.03,.41),p(u,48.39,.49),.252,.26)
    # Radial voussoirs and oculus above the recessed prow entrance.
    edge,_ = _wall((x,y-9.27),(x+1,y-9.27))
    d.tube("concrete",edge(0,7.39,-.76),edge(0,7.39,.484),1.63,32)
    _boss(d,edge,0,7.39,1.63,.51,"ink",32)
    for i in range(24):
        a = i*tau/24
        def pt(r,b):
            return edge(r*cos(b),7.39+r*sin(b),.54)
        d.surface("paper" if i%3 else "ceramic",
                  [pt(r,a+off) for r,off in ((1.14,.006),(1.61,.006),
                   (1.61,tau/24-.006),(1.14,tau/24-.006))],[(0,1,2,3)])
        if i%3 == 0:
            d.beam("brass",edge(0,7.39,.57),pt(1.14,a),.062)
            if hasattr(d.s,"glazing"):
                from ny_glazing import triangle
                triangle(d,[pt(1.101,a+.022),pt(1.101,a+pi/4-.022),pt(0,a)],3)
    _boss(d,edge,0,7.39,.21,.63,"brass")


def _times(d, x, y):
    # Narrow maintenance galleries and battens just below the sign panels.
    front = y-8.58
    for j,z in enumerate((9.72,20.72,38.72,53.72)):
        for side in (-1,1):
            u = x+side*8.93
            d.beam("rust",(u,front-.86,z-.93),(u,front-3.32,z),.122)
        d.block("hatch",(x,front-2.88,z),(20.27,1.27,.132))
        for h in (0,.71):
            d.block("steel",(x,front-3.51,z+h),(20.27,.079,.103))
        for i in range(-6,7):
            u = x+1.65*i
            d.beam("rust",(u,front-3.51,z),(u,front-3.51,z+.71),.062)
            if (i+j)%3==0:
                d.block("dark",(u,front-3.34,z+.22),(.58,.38,.32),rot=(-21,0,0))
                d.block("fault_warm" if i==0 else "zinc",(u,front-3.572,z+.265),
                        (.44,.06,.171),rot=(-21,0,0))
    # The old New Year's Eve ball is stranded halfway down a braced mast.
    v = front+1.3
    d.block("steel",(x,v,58.29),(4.8,2.52,.63))
    d.tube("zinc",(x,v,58.5),(x,v,74.82),.174,12)
    for s in (-1,1):
        d.beam("rust",(x+s*5,v,58),(x,v,66.92),.168)
        d.beam("steel",(x+s*8.92,front-.9,66.73),(x,v,66.73),.27)
    def point(i,j):
        a = i*tau/16+j*pi/16
        b = j*pi/8
        return x+1.94*sin(b)*cos(a),v+1.94*sin(b)*sin(a),70.65+1.94*cos(b)
    for j in range(8):
        for i in range(16):
            a,b,c,e = point(i,j),point(i+1,j),point(i,j+1),point(i-1,j+1)
            for k,tri in enumerate(((a,c,b),(a,e,c))):
                if (j==0 and k==0) or (j==7 and k==1):
                    continue
                code = (7*i+11*j+3*k)%23
                mat = ("fault_cyan" if code==1 else "fault_warm" if code==2 else
                       ("dark","steel","blue","zinc")[code%4])
                d.surface(mat,tri,[(0,1,2)])


def build(d, kind, x, y):
    if hasattr(d.s,"glazing"):
        import ny_landmark_glazing
        ny_landmark_glazing.build(d,kind,x,y)
    {"empire":_empire, "chrysler":_chrysler, "wtc":_trade,
     "flatiron":_flatiron, "times":_times}[kind](d,x,y)
