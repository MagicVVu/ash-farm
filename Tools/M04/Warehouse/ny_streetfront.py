"""Walk-in ground floors and blast-damaged shopfronts. Local metres, south at -Y."""
from math import cos, hypot, sin, tau
from random import Random

import ny_rooms


def _breach(d, rng, x, front, side, width):
    """A sheared flank of the shop window, with aggregate, bent ties and glass."""
    def p(u, v, z):
        return x + side*u, front+v, z
    # The broken edge has depth. Front and back windings are opposite.
    lip = [(0,.87),(.47,.93),(.36,1.06),(.39,1.21),(.15,1.28),
           (.20,1.64),(.04,1.86),(.22,2.08),(.16,2.27),(.6,2.53),(.84,2.65)]
    pts = [p(-u*width,v,z) for u,z in lip for v in (0,.23)]
    n = len(pts)
    pts.extend([p(.03,v,z) for v in (0,.23) for z in (.87,2.65)])
    edge = [(i,i+1,i+3,i+2) for i in range(0,n-2,2)]
    wall = [(n,*range(0,n,2),n+1),(n+3,*range(n-1,0,-2),n+2)]
    for mat, faces in (("concrete_dark",edge),("shale",wall)):
        d.surface(mat,pts,[f[::-1] if side>0 else f for f in faces])
    for k in range(3):
        a = p(-.03,.04+k*.06,1.91+k*.21)
        b = p(-rng.uniform(.46,.72),-.08,1.84+k*.23)
        d.beam("rust",a,b,.028)
        d.beam("rust",b,p(-.78-k*.1,-.19,1.47+k*.21),.03)
    # Shards embedded in the channel catch light when seen from either side.
    for j in range(4):
        u = -.5 - j*.24
        d.surface("zinc",[p(u,.13,.84),p(u-.23,.13,.84),p(u-.17,.08,rng.uniform(.94,1.39))],
                  [(0,1,2),(2,1,0)])
    for j in range(4):
        u = rng.uniform(-.66,.22)
        r = rng.uniform(.09,.31)
        v = -rng.uniform(.18,.81)
        verts = [p(u+du*r,v+dv*r,.09) for du,dv in ((-1,-1),(1,-.56),(.72,.94),(-.4,.81))]
        verts.append(p(u+.07,v,.14+r))
        d.surface(rng.choice(("concrete","shale","basalt")),verts,
                  [(i,(i+side)%4,4) for i in range(4)])


def _impact(d, r, x, front, z, scale, clearance):
    """Concentric shell spall, with streaks leading away from the crater."""
    n = 11
    angles = [tau*(i+r.uniform(-.27,.27))/n for i in range(n)]
    shape = [(cos(a)*r.uniform(.7,1.36),sin(a)*r.uniform(.7,1.36)) for a in angles]
    rays = []
    for u,v in shape[::3]:
        # Measure width across the ray. A fixed X offset collapses horizontal
        # cracks into slivers and leaves their tips without a tangent in UE.
        length = hypot(u,v)
        nx, nz = v/length, -u/length
        rays.append([(u*f+nx*width, v*f+nz*width)
                     for f,width in ((.51,0),(.56,.067),(1.18,-.06),(1.23,-.1),(1.68,.035))])
    # Fit the complete mark inside the pier without flattening its outer tips.
    reach = max(abs(u) for outline in (shape, *rays) for u,v in outline)
    scale = min(scale, (clearance-.03)/reach)
    skin = front-(.18 if z>3 else 0.)
    for size,depth,mat in ((1.,.009,"soot"),(.65,.018,"concrete_dark"),(.43,.027,"fissure")):
        d.surface(mat,[(x+u*size*scale,skin-depth,z+v*size*scale) for u,v in shape],
                  [tuple(range(n))])
    for ray in rays:
        d.surface("fissure",[(x+u*scale,skin-.023,z+v*scale) for u,v in ray],
                  [(0,1,2,3),(3,2,4),(3,2,1,0),(4,2,3)])


def _fascia(d, r, x, front, w, shade, style, house, special):
    """Buckled awnings, turnbuckles and a torn hem clear of the door lintel."""
    length = min(w*.39, 4.4) if house else w*.43
    reach = 1.56 if house else 1.32
    n = max(6,round(length*1.7))
    eave = []
    for i in range(n+1):
        u = x+length*(2*i/n-1)
        z = 2.94+r.uniform(-.08,.05)
        if i==n:
            z -= r.uniform(.04,.47)
        drop = r.uniform(.32,.68) if i==n-1 else r.uniform(.08,.2)
        eave.extend([(u,front,3.26),(u,front-reach,z),(u-.05,front-reach-.04,z-drop)])
    for j in range(n):
        i = j*3
        faces = [(i,i+1,i+4,i+3),(i+1,i+2,i+5,i+4)]
        if j==n-2:
            faces = [(i,i+1,i+3),(i+1,i+2,i+4)]
        d.surface(shade if j%4 else "canvas",eave[i:i+6],
                  [tuple(k-i for k in f) for f in faces+[f[::-1] for f in faces]])
    for side in (-1,1):
        u = x+side*(length-.2)
        d.beam("steel",(u,front+.03,2.28),(u,front-reach,2.88),.074)
    if not special and not house and r.random()<.16:
        label = ("LAUNDRY","MARKET","PHARMACY","REPAIR","DINER","BOOKS","HOTEL","OPEN","SEEDS","SUPPLY")[style]
        u = x+r.choice((-1,1))*length*.46
        d.block("ink",(u,front-1.46,3.12),(4.36,.15,.9))
        d.sign(r.choice(("paper","fault_amber","fault_warm","old_paint")),label,(u,front-1.56,3.1),.54)
        d.block("rust",(u,front-1.58,2.64),(4.5,.1,.09))
        return u


def _shutter(d, r, x, front, z, side, span):
    """The tail of a seized roller shutter hangs over one window."""
    drop = r.uniform(.26,.91)
    count = max(3, round(span/.46))
    for i in range(count):
        a = x+side*span*i/count
        b = x+side*span*(i+1)/count
        bottom = z-drop*r.uniform(.56,1.14)
        bend = front-r.uniform(.08,.29)
        points = [(a,front-.07,z),(b,front-.07,z),(b,bend,bottom),
                  ((a+b)/2,bend-.09,bottom-.15),(a,bend,bottom+.04)]
        mat = r.choice(("rust","steel","rust","concrete_dark"))
        d.surface(mat,points,[(0,1,2,3,4),(4,3,2,1,0)])
    d.block("dark",(x+side*span*.5,front-.08,z),(span+.14,.26,.14))


def _panel_box(d, x, front, r):
    """Rusted emergency disconnect, hardware, hazard stripes and conduit."""
    def box(mat,dx,dz,width,height,projection):
        d.block(mat,(x+dx,front-projection,dz),(width,.052,height))
    d.block("rust",(x,front-.16,1.45),(.65,.32,.92))
    box("dark",0,1.48,.58,.77,.335)
    box("painted" if r.random()<.5 else "olive",.02,1.31,.53,.43,.374)
    box("zinc",0,1.72,.39,.17,.38)
    box("amber_arc" if r.random()<.43 else "ink",-.062,1.72,.15,.049,.409)
    for i in range(3):
        box("ink",.02,1.23+.067*i,.32,.031,.408)
    for dx in (-.18,.18):
        d.beam("steel",(x+dx,front-.14,.12),(x+dx,front-.14,1.12),.054)
    d.beam("rubber",(x,front-.13,1.83),(x+.11,front-.13,3.17),.076)
    for i in range(4):
        u = x-.51+.26*i
        d.surface("old_paint",[(u+t,front-.02,z) for t,z in
                  ((0,.56),(.14,.56),(.29,.82),(.15,.82))],[(0,1,2,3)])


def stair_belt(d, material, x, y, w, depth, bottom, top, cap=False):
    """A real hole in the collision mesh. Match the rectangular well in CityStoreys."""
    def loop(a,b,lo,hi,z):
        return [(x+i,y+j,z) for i,j in ((a,lo),(b,lo),(b,hi),(a,hi))]
    verts = []
    for z in (bottom,top):
        verts.extend(loop(-w/2,w/2,-depth/2,depth/2,z))
        verts.extend(loop(-1.20,1.20,-1.25,2.55,z))
    faces = []
    for i in range(4):
        j = (i+1)%4
        faces.append((i,j,j+8,i+8))
        faces.append((i,i+4,j+4,j))
        if not cap:
            faces.append((i+8,j+8,j+12,i+12))
            if top-bottom < .5:
                faces.append((j+4,i+4,i+12,j+12))
    if cap:
        faces.append((8,9,10,11))
    d.surface(material,verts,faces)


def ground_floor(d, rng, kind, wall, x, y, w, h, z, style=None):
    """Replace the bottom of a solid block. Keep the upper skyline RNG unchanged."""
    front, rear = y-h/2,y+h/2
    house = kind=="house"
    if house:
        shade = "dark"
    else:
        shade = rng.choice(("oxblood","brass","olive","painted","rust","canvas"))
        # The old canopy drew two rotations on the shared parcel stream.
        rng.choice((0,0,0,12))
        rng.choice((0,0,0,-4))
    r = Random(round(x*100)*1000003+round(y*100))
    if style is None:
        style = r.randrange(10)
    roof = 4.85 if kind=="times" else 3.18
    # The same parcel replay is used by the UE runtime schedule. Only the
    # district export needs a cut, not the independent surveys of its facade.
    d.stair_cut = False
    if getattr(d, "open_stairs", False) and kind in ("house", "row", "tenement"):
        from ny_walkup_plans import uses_stair
        d.stair_cut = uses_stair(x, y, kind)
    if d.stair_cut:
        stair_belt(d,wall,x,y,w,h,roof,z,cap=getattr(d,"pitched",False))
    else:
        d.block(wall,(x,y,(z+roof)/2),(w,h,z-roof))
    d.block("shop_floor" if kind in ("tenement","tower","times") else "floor",
            (x,y,.07),(w,h,.14))
    d.entry(kind if kind=="times" else f"{kind}_{style}",
            (x,front-2.12,.106),(x,front,.14),(x,y+.63,.14))
    a = w/2
    # Deep broken display windows flanking the portal. The rear clerestory
    # lets light through to the rooms on the far side of the partitions.
    gap = 1.31 if kind!="times" else 2.08
    sill = 1.04 if house else .87
    d.block(wall,(x,rear-.12,.88),(w,.24,1.76))
    d.block(wall,(x,rear-.12,(2.65+roof)/2),(w,.24,roof-2.65))
    d.block("steel",(x,rear-.12,2.205),(.12,.23,.89))
    d.block(wall,(x,front+.12,(2.65+roof)/2),(w,.24,roof-2.65))
    blown = r.choice((-1,1))
    if hasattr(d.s,"glazing"):
        import ny_glazing
        ny_glazing.shop(d,x,y,w,h,kind,blown)
    pier = min(a*.3,2.45)
    for s in (-1,1):
        u = x+s*(a-.12)
        # Offset side windows, one per bay. Preserve a substantial party wall.
        d.block(wall,(u,y,.62),(.24,h-.48,1.24))
        d.block(wall,(u,y,(roof+2.54)/2),(.24,h-.48,roof-2.54))
        for j in (-1,0,1):
            d.block(wall,(u,y+j*h*.389,1.89),(.24,h*.222-.48,1.3))
        d.block(wall,(x+s*(a-pier/2),front+.12,1.335),(pier,.24,2.67))
        d.block("concrete_dark",(x+s*(a+gap)/2,front+.11,sill/2),(a-gap,.26,sill))
        d.block("steel",(x+s*(a-pier+gap)/2,front+.1,sill+.012),(a-pier-gap,.38,.085))
        d.block("dark",(x+s*(gap+.135),front+.075,1.37),(.27,.35,2.74))
        d.block("rust",(x+s*(gap+.035),front-.13,1.37),(.115,.11,2.74))
        for dz in (.38,.53,1.98):
            d.block("old_paint",(x+s*(gap+.03),front-.191,dz),(.12,.021,.066))
        span = a-pier-gap-.28
        if s==blown:
            _breach(d,r,x+s*(a-pier),front,s,min(span*.64,1.28))
            _impact(d,r,x+s*(a-pier*.51),front,1.95,r.uniform(.36,.61),pier*.49)
        else:
            for j in range(2):
                p = x+s*(gap+.23)
                q = x+s*(a-pier+.13)
                d.beam("wood" if j==0 else "rust",(p,front-.077-j*.082,sill+.22+j*.98),
                       (q,front-.077-j*.082,2.33-j*.93),.093,.235)
        if span > 3.2:
            for i in range(1,round(span/2)):
                dx = gap+.26+span*i/round(span/2)
                d.block("steel",(x+s*dx,front+.1,1.76),(.09,.18,1.79))
    d.block("dark",(x,front-.084,2.715),(gap*2+.66,.31,.22))
    d.block("warm",(x,front-.249,2.717),(gap*1.36,.053,.058))
    d.block("tread",(x,front-.425,.12),(gap*2,.85,.04))
    if kind=="times":
        _radio(d,x,y,w,h)
    else:
        old_sign = _fascia(d,r,x,front,w,shade,style,house,kind=="tenement")
        detail = None
        if hasattr(d,"shopfront"):
            detail = d.shopfront(kind,style,x,y,w,h,z,blown,old_sign,wall)
        ny_rooms.furnish(d,style,x,y,w,h,detail)
        _shutter(d,r,x+blown*(gap+.29),front,2.67,blown,min(span-.25,5.68))
        if r.random()<.71:
            _panel_box(d,x-blown*(a-pier*.47),front,r)
        # A torn concrete band and bolts at the base of the battered jamb.
        for s in (-1,1):
            d.block("steel",(x+s*(gap+.22),front-.1,.32),(.43,.34,.44))
            for dz in (.24,.42):
                d.block("zinc",(x+s*(gap+.16),front-.29,dz),(.055,.052,.055))
    # Vary street silhouettes: split water pipes, loose high voltage leads,
    # dark drip lines and chipped ledges cast shadows above most entries.
    if z>5.3:
        side = -blown
        u = x+side*(a-.49)
        end = min(z-.29,r.uniform(7,17))
        d.beam("rust",(u,front-.35,3.36),(u,front-.35,end),.17)
        d.beam("steel",(u,front-.35,3.42),(u-side*.62,front-.49,3.15),.16)
        for k in range(4, int(end), 3):
            d.block("dark",(u,front-.236,k),(.26,.55,.1))
        _impact(d,r,x+blown*(a-1.07),front,min(z-1.1,5.68),.81,1.07)
        if r.random()<.47:
            left = x-a*.8
            for i in (0,5):
                d.block("steel",(left+w*.153*i,front-.24,4.72+.13*i),(.18,.54,.19))
            for i in range(5):
                def loose(k):
                    return left+w*.153*k,front-.44-.18*sin(k*.628),4.72-.212*k*(5-k)+.13*k
                d.beam("rubber",loose(i),loose(i+1),.056)
        if kind=="tower" or (kind=="row" and r.random()<.42):
            for i in range(4,int(z),6):
                d.block("concrete_dark",(x,front-.19,i-.41),(w+.28,.49,.17))


def _radio(d,x,y,w,h):
    """Times Square's abandoned emergency newsroom."""
    def box(mat,u,v,z,a,b,c,roll=0):
        d.block(mat,(x+u,y+v,z),(a,b,c),rot=(0,0,roll))
    def wire(mat,a,b,size):
        d.beam(mat,(x+a[0],y+a[1],a[2]),(x+b[0],y+b[1],b[2]),size)
    back = h/2-.68
    # A full broadcast set with a dead camera, former show curtains and a
    # staggered wall of noisy CRTs. Keep the middle aisle clear of the stage.
    box("wood",0,4,.215,15.5,5.7,.15)
    for side in (-1,1):
        for j in range(9):
            box("oxblood",side*(5.14+j*.49),back-.27*(j%2),2.46,.65,.58,4.54,side*16)
        for j in range(4):
            v=1.14-j*2.3
            for i in range(3):
                u=side*(4.2+i*1.12)
                box("steel",u,v,.49,.096,.096,.7)
                box("rust",u,v,.86,.91,.81,.21)
                box("oxblood",u,v-.34,1.25,.91,.17,.74)
                for k in (-1,1):
                    box("wood",u+.47*k,v,1.06,.08,.79,.09)
            box("rubber",side*(w/2-.51),v,1.72,.22,1.19,3.16)
            for i in range(5):
                box("steel",side*(w/2-.7),v,.54+i*.58,.23,1.01,.45)
                box("warm" if (i+j)%4==0 else "ink",side*(w/2-.85),v,.56+i*.58,.12,.32,.058)
        wire("steel",(side*6.7,-4.5,4.43),(side*6.7,5.4,4.43),.16)
        for v in (-4,0,4):
            box("dark",side*6.7,v,4.11,.81,1.25,.53)
            box("warm",side*6.7,v,3.83,.73,1.1,.05)
    box("steel",0,back-.15,.36,9.35,1.02,.44)
    for j in range(3):
        for i in range(-3,4):
            u,v = i*1.33, back-.15
            box("dark",u,v,1.05+j*1.02,1.28,.74,.97)
            box("painted" if (i+j)%4 else "ink",u,v-.405,1.05+j*1.02,1.1,.08,.77)
            for k in range(3):
                box("frost" if (i+4*j+k)%10==0 else "zinc",u,v-.454,.84+j*1.02+.21*k,.91,.024,.03)
    box("ink",0,back-.26,4.02,9.6,.58,.9)
    for u in (-4,4):
        box("rust",u,back-.26,4.65,.13,.21,.42)
    d.sign("warm","WNY  /  LAST BROADCAST",(x,y+back-.58,4.02),.51)
    box("painted",0,3.8,.86,5.44,1.14,1.14)
    box("brass",0,3.8,1.49,5.78,1.48,.12)
    d.sign("paper","42    NEWS",(x,y+3.21,.91),.5)
    for s in (-1,1):
        box("paper",1.32*s,3.73,1.57,.62,.42,.025,s*13)
        wire("dark",(s*.65,3.7,1.56),(s*.97,3.87,1.98),.05)
        box("ink",s,3.87,2,.21,.17,.14)
    for u,v in ((-2.62,-1.3),(2.91,-4.56)):
        for i in range(3):
            wire("steel",(u,v,1.59),(u+.58*cos(i*tau/3),v+.58*sin(i*tau/3),.14),.077)
        box("dark",u,v,1.74,.58,.82,.43)
        d.tube("rubber",(x+u,y+v+.35,1.75),(x+u,y+v+.65,1.75),.16,10)
        box("signal",u,v-.43,1.84,.09,.05,.06)
    box("rust",0,-2.15,4.4,15,.27,.21)
    for i in range(8):
        box("warm" if i in (1,4,7) else "ink",-5.95+1.7*i,-2.15,4.22,1.29,.26,.17)
