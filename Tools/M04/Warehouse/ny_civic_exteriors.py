"""Street elevations in the original ny_services lot frames, in metres.

Use the existing pier and roof lines. Broken bays stay open, including the
missing terminal roof panel, stadium sectors and the sixth tent in each camp.
"""
from math import cos, hypot, sin, tau

from ny_glazing import triangle, window


def _bay(p, a, b, low, high, columns=2, rows=1, style=0):
    """Read a sill from left to right as viewed from the street."""
    window(p.d, [p.at(*pt,z) for pt,z in ((a,low),(b,low),(b,high),(a,high))],
           columns=columns, rows=rows, style=style)


def _clear_runs(start,stop,posts):
    """Clip the glazing to the union of load-bearing piers and repair posts."""
    for a,b in sorted(posts):
        if a-start>.36:
            yield start,a
        start=max(start,b)
    if stop-start>.36:
        yield start,stop


def _arch(p,x,y,z,r,rise,thick,mat,fan=False):
    """Segmental surround with a recessed soffit and an optional fanlight."""
    points = []
    rays = []
    for i in range(13):
        a = i*tau/24
        u,v = cos(a),sin(a)
        points.extend(((x+r*u,y+.25,z+rise*v),(x+r*u,y,z+rise*v),
                       (x+(r+thick)*u,y,z+(rise+thick)*v),
                       (x+(r+thick)*u,y+.25,z+(rise+thick)*v)))
        if fan and i in (2,4,6,8,10):
            p.line("brass",(x,y+.06,z),(x+r*u,y+.06,z+rise*v),.059)
        if fan and i%2==0:
            rays.append(((r-.042)*u,(rise-.158)*v))
    for a,b in zip(rays,rays[1:]):
        # Trim the longer ray to the shorter chord for each equal-leg pane.
        length=min(hypot(*a),hypot(*b))
        def rim(u,v):
            f=length/hypot(u,v)
            return p.at(x+u*f,y+.184,z+.102+v*f)
        triangle(p.d,[rim(*a),rim(*b),p.at(x,y+.184,z+.102)],2)
    p.mesh(mat,points,[(i,i+1,i+5,i+4) for i in range(36) if i%4!=3])
    p.box(mat,x,y-.035,z+rise+thick*.5,thick*1.55,.18,thick*1.56)


def _assembly(p,station):
    # Five governor's room lights at City Hall, three broad window bays on
    # the terminal. Smaller neighbourhood stations keep a straight transom.
    cx,cy,_ = p.origin
    grand = station and 150<cx<380 and 420<cy<750
    count = 3 if station else 5
    pitch = 16.8/count
    for i in range(count):
        x = (i-(count-1)/2)*pitch
        r = pitch*.397
        h = 1.74 if grand else .98
        spring = 9.86-h
        _bay(p,(x-r,-5.751),(x+r,-5.751),5.14,spring-.084,4,2)
        for s in (-1,1):
            p.box("concrete",x+s*(r+.114),-5.79,(5+spring)/2,.23,.38,spring-5)
            p.face("zinc",x+s*r*.48,-5.82,(5+spring)/2,.071,spring-5)
        if grand or not station:
            _arch(p,x,-5.98,spring,r,h,.24,"ceramic",True)
        else:
            posts=[(x+j*.88-.0525,x+j*.88+.0525) for j in range(-2,3)]
            for left,right in _clear_runs(x-r,x+r,posts):
                _bay(p,(left,-5.759),(right,-5.759),spring+.08,9.88,1)
            for j in range(-2,3):
                p.face("steel",x+j*.88,-5.86,9.34,.105,1.13)
            p.box("brass",x,-5.83,9.94,4.9,.22,.14)
        for z in (spring,5.06):
            p.box("concrete_dark",x,-5.87,z,pitch-.21,.38,.17)
        p.face("brass",x,-5.85,(spring+5)/2,.092,spring-5)
    for s in (-1,1):
        for z in (3,8):
            x = 11.8*s
            p.box("ceramic",x,-5.61,z-1.63,5.52,.61,.22)
            for dx in (-1.41,1.41):
                p.face("zinc",x+dx,-5.55,z,.092,3.13)
                _bay(p,(x+dx-1.15,-5.542),(x+dx+1.15,-5.542),z-1.52,z+1.59,2,3)
            p.face("brass",x,-5.57,z+.51,5.21,.105)
        for a,b in _clear_runs(-4.05,10.65,[(v-.275,v+.275) for v in (-1,3.3,7.6)]):
            u=15.206*s
            l,r=(a,b) if s>0 else (b,a)
            _bay(p,(u,l),(u,r),6.55,9.45,max(2,round((b-a)/1.21)),2)
        if station:
            # Radial clock surround above the station inscription.
            for j in range(5):
                u = s*(2.28+j*1.28)
                z = 10.7+6.62*(1-(u/10)**2)**.5
                p.box("brass" if grand else "steel",u,-7.79,(12+z)/2,.114,.2,z-12)
            if grand:
                for j in range(5):
                    p.line("ceramic",(s*1.67,-8.42,13.14+j*.34),
                           (s*(3.64+j*.37),-8.12,12.65+j*.59),.214)
        else:
            # Roof balustrades terminate at the original pediment.
            p.box("ceramic",s*12.32,-5.38,11.74,5.99,.43,.21)
            for i in range(11):
                p.box("concrete",s*(9.67+i*.528),-5.38,11.16,
                      .41 if i%5==0 else .16,.25,.96)
            p.line("concrete",(0,-9.96,15.42),(s*9.5,-9.96,12.03),.26)
    if not station:
        for j in range(12):
            a = tau*j/12
            p.face("ink",.78*sin(a),-10.53,13.38+.78*cos(a),.073,.102)
    p.box("ceramic",0,-9.89,11.97,19.19,.4,.2)
    for i in range(-14,15):
        if i not in (-9,-8,5):
            p.box("concrete",i*.63,-9.895,10.59,.31,.25,.254)


def _theatre(p):
    # Recessed ticket windows, a stepped sunburst over each fin and the
    # narrow return marquees seen obliquely down the cross street.
    for s in (-1,1):
        x = 8.5*s
        p.box("brass",x,-9.11,1.93,2.32,.39,2.67)
        p.face("ink",x,-9.33,1.93,2.06,2.44)
        _bay(p,(x-1,-9.354),(x+1,-9.354),1.45,3.1,8)
        p.box("steel",x,-9.49,1.08,2.5,.77,.134)
        for i in range(-3,4):
            p.face("brass",x+.25*i,-9.36,2.27,.042,1.65)
        p.sign("paper","TICKETS",x,-9.38,1.29,.234)
        for i in range(3):
            u = s*(5.5+3*i)
            z = 20-i*2.5
            for j in range(-2,3):
                p.line("brass" if abs(j)!=1 else "steel",(u,-9.14,z-3.06),
                       (u+j*.51,-9.14,z-.25-abs(j)*.31),.114)
                p.face("fault_amber" if (i+j)%3==0 else "brass",u+j*.51,
                       -9.22,z-.28-abs(j)*.31,.122,.235)
            p.box("concrete_dark",u,-8.79,z,2.83,.88,.21)
            for side in (-1,1):
                p.box("brass",u+side*.81,-9.21,8.58,.083,.13,5.87)
        for z in (5.46,6.91):
            p.box("brass",s*9.49,-10.6,z,.23,3.12,.086)
        for i in range(7):
            p.box("ink" if i%3 else "fault_warm",s*9.49,-11.94+i*.422,6.15,.19,.108,1.22)
        for i in range(5):
            p.box("steel",s*(1.19+i*1.69),-11.26,4.76,.121,1.82,.101)
    for i in range(32):
        a = tau*i/32
        p.face("ink" if i in (3,4,13,23) else "old_paint",
               3.37*sin(a),-9.73,15+3.37*cos(a),.139,.139)


def _public(p,kind):
    # Respect the original asymmetrical grid (-13 to +11) and the exposed
    # plywood bracing. Dress the back of each recess rather than sealing it.
    from ny_architecture import printed
    levels = {"hospital":5,"school":3,"police":4,"shelter":2}[kind]
    roof = levels*3.8
    for i in range(1,levels):
        z = 3.8*i+2.65
        # Trace the original dark window band, cutting at concrete posts.
        for a,b in _clear_runs(-13,13,[(u-.325,u+.325) for u in range(-13,14,4)]):
            _bay(p,(b,11.403),(a,11.403),z-.902,z+.902,max(1,round((b-a)/1.1)),2)
        for side in (-1,1):
            u=13.057*side
            for a,b in _clear_runs(-6.35,11.35,[(v-.355,v+.355) for v in (-5,.3,5.6,10.9)]):
                l,r=(a,b) if side>0 else (b,a)
                _bay(p,(u,l),(u,r),z-.902,z+.902,max(1,round((b-a)/1.12)),2)
        for j in range(6):
            x = -11+4*j
            if (kind=="hospital" and j<2) or (kind=="school" and abs(x)<3):
                continue
            variant = (round(p.origin[0]/48)+i*5+j*3)%8
            _bay(p,(x-1.716,-6.409),(x+1.716,-6.409),z-.902,z+.902,4,2,variant)
            printed(p.d,[p.at(x+dx,-6.398,z+dz) for dx,dz in
                         ((-1.77,-.92),(1.77,-.92),(1.77,.92),(-1.77,.92))],
                    (variant%4*512,720+variant//4*352,512,352),"sash")
            if i>1:
                p.box("ceramic",x,-7.065,z-.886,3.51,.35,.147)
                if variant!=3:
                    p.face("steel",x,-6.51,z,.121,1.82)
    p.box("concrete_dark",0,-7.16,roof+.11,27.97,.61,.21)
    if kind=="school":
        for i in range(12):
            a = tau*i/12
            p.face("ink",1.51*sin(a),-8.38,14.6+1.51*cos(a),.11,.182)
        for z in (12.38,16.83,17.56):
            p.box("ceramic",0,-8.04,z,5.38,.54,.23)
        for s in (-1,1):
            for j in range(3):
                p.box("ceramic",s*(6.5+j*2.71),-7.27,11.04,.53,.74,.68)
    elif kind=="hospital":
        for dx in (-2.39,2.39):
            p.box("concrete_dark",-8.65+dx,-9.09,8.08,.48,.26,14.97)
        for j in range(10):
            p.box("steel",-8.65,-9.16,5.49+.39*j,3.94,.36,.162,(-24,0,0))
        for j in range(12):
            a = tau*j/12
            x,y = 4+7.51*cos(a),2+7.51*sin(a)
            p.box("ink",x,y,19.49,.18,.18,.35)
            p.box("signal" if j%4==0 else "brass",x,y,19.72,.14,.14,.17)
    elif kind=="police":
        for s in (-1,1):
            x = 5.71*s
            p.line("steel",(x,-7,2.65),(x,-8.02,3.48),.12)
            p.box("brass",x,-8,3.5,.66,.63,.134)
            p.pipe("patina",(x,-8,3.52),(x,-8,4.04),.297)
            p.box("steel",x,-8,4.08,.73,.72,.11)
            p.face("paper",x,-8.31,3.79,.217,.17)
    else:
        for i in range(8):
            x = -12.73+i*.78
            p.face("olive" if i%2 else "canvas",x,-12.47,2.89,.77,.36)
        for x in (-12.6,-7.4):
            p.line("steel",(x,-12,3.04),(x,-7.03,4.19),.092)


def _fire(p):
    # Rusticated surrounds and arched engine bays. The central shutter is up.
    for x in (-5,2,9):
        _arch(p,x,-7.98,4.81,2.78,.83,.285,"ceramic")
        for s in (-1,1):
            u = x+3.03*s
            p.box("concrete",u,-7.5,2.43,.51,.92,4.86)
            for j in range(7):
                p.face("concrete_dark",u,-7.975,.54+j*.64,.51,.045)
            p.face("brass",x+1.35*s,-7.317,8.54,.11,2.69)
            u=x+1.29*s
            _bay(p,(u-1.18,-7.311),(u+1.18,-7.311),7.28,9.88,2,3)
        p.face("zinc",x,-7.312,8.97,4.98,.106)
        p.box("ceramic",x,-7.31,7.19,5.44,.61,.198)
        if x!=2:
            for j in range(6):
                p.face("brass",x+(j-2.5)*.86,-7.864,4.18,.066,.61)
    for z in (3.4,10.1,16.13):
        p.box("ceramic",-11.6,-8.11,z-1.67,3.89,.63,.21)
        p.face("steel",-11.6,-8.208,z+.53,3.28,.14)
        for u in (-12.48,-10.72):
            _bay(p,(u-.76,-8.198),(u+.76,-8.198),z-1.56,z+1.62,1,3)


def _airport(p):
    # Separate the two arrivals frontages without replacing the damaged
    # apron roof. JFK evokes the TWA headhouse, LGA the Terminal B overhang.
    jfk = p.origin[1]<400
    for s in (-1,1):
        if jfk:
            # Concrete shells splay out at their tips. Tie each to a Y pier
            # rooted in an existing landside window post.
            pts = []
            for i in range(17):
                t = i/16
                u = s*24*t
                h = 8.32+4.15*t*t
                pts.extend(((u,41,8.94),(u,50.3-t*t*3.6,h),
                            (u,50.3-t*t*3.6,h-.47),(u,41,8.47)))
            faces = [(i,i+1,i+5,i+4) for i in range(64) if i%4!=3]
            faces.append((64,65,66,67))
            p.mesh("ceramic",pts,faces if s<0 else [f[::-1] for f in faces])
            for dx,z in ((4,8.26),(16,9.84)):
                p.line("ceramic",(10*s,42.38,5.24),(dx*s,48,z),.66)
        else:
            p.box("zinc",s*18,45.41,8.76,36,8.13,.29)
            for i in range(6):
                u = s*(i+.5)*6
                p.line("steel",(u-3,49.23,7.33),(u+3,49.23,8.62),.127)
                p.line("steel",(u,42.56,4.36),(u,49.23,8.62),.215)
            p.box("ceramic",s*18,49.25,7.33,36,.28,.211)
        p.box("painted" if jfk else "patina",s*10,43,4.09,12,.39,1.036)
        p.d.sign("paper","JFK   /   ARRIVALS" if jfk else "LGA   /   ARRIVALS",
                 p.at(s*10,43.24,4.09),.626,"back")
    for s in (-1,1):
        y=29+s*13.24
        # The old mullions belong to the mesh. Subdivide their spans
        # rather than placing a second set of uprights across them.
        posts=[(-57.8+i*3.06-.0525,-57.8+i*3.06+.0525) for i in range(34)]
        # Both terminal doors leave a six metre break in the lower curtain.
        for j in (-1,1):
            for i in range(6 if j==1 else 8):
                x=j*(6.5+i*7)
                _bay(p,(x+3.155*s,y),(x-3.155*s,y),1.085,3.45,4,2)
        # Interrupt the upper airside wall at the supporting ribs and
        # boarding tunnels, retaining transoms over the latter.
        ribs=[(-54+i*10.4-.63,-54+i*10.4+.63) for i in range(10)]
        bridges=[(x-1.71,x+1.71) for x in (-50,-27,9,32)]
        if s<0:
            for lo,hi,extra in ((4.84,7,ribs+bridges),(7.325,9.16,ribs)):
                for l,r in _clear_runs(-58.49,44.49,posts+extra):
                    _bay(p,(l,y),(r,y),lo,hi,max(1,round((r-l)/1.67)))
        else:
            for l,r in _clear_runs(-58.49,44.49,posts):
                _bay(p,(r,y),(l,y),4.84,9.16,max(1,round((r-l)/1.53)),2)
        u=-7+51.54*s
        _bay(p,(u,29-13.14*s),(u,29+13.14*s),4.84,9.16,16,2)
    for i in range(34):
        x = -57.8+i*3.06
        for y in (15.74,42.24):
            p.box("zinc",x,y,6.88,.105,.24,4.13)
    for i,x in enumerate((-50,-27,9,32)):
        p.box("ink",x,-.55,5.54,3.87,.241,1.62)
        p.sign("old_paint",f"{'A' if jfk else 'B'} {i+1:02}",x,-.692,5.51,.871)
        for s in (-1,1):
            for j in range(6):
                p.box("dark",x+s*1.71,4.55+j*1.78,6.07,.084,1.56,1.32)
                _bay(p,(x+s*1.78,4.55+j*1.78-.76*s),
                     (x+s*1.78,4.55+j*1.78+.76*s),5.43,6.71)
            p.box("old_paint",x+s*1.73,9,4.91,.085,11.09,.183)


def _tower(p):
    for i in range(12):
        a = tau*i/12
        def at(r,z):
            return 60+r*cos(a),27+r*sin(a),z
        # The control cab flares outward. Two slanted strips follow its
        # dodecagonal shell, each inscribed to the narrower bottom chord.
        mid=a+tau/24
        c,s=cos(mid),sin(mid)
        for z,r in ((30,7.1),(32,8)):
            half=r*sin(tau/24)-.086
            pts=[]
            for u,v in ((-half,0),(half,0),(half,1),(-half,1)):
                b=(r+.9*v)*cos(tau/24)+.047
                pts.append(p.at(60+b*c-u*s,27+b*s+u*c,z+2*v))
            window(p.d,pts,columns=3)
        p.line("zinc",at(7.12,30),at(8.94,34),.167)
        p.line("steel",at(8.72,35),at(8.72,35.87),.098)
        p.line("steel",at(8.72,35.87),
               (60+8.72*cos(a+tau/12),27+8.72*sin(a+tau/12),35.87),.074)
    p.box("dark",60,23.21,3.94,6.62,.38,1.081)
    p.sign("paper","CONTROL",60,22.99,3.94,.583)


def _stadium(p):
    # Follow the exact bowl chords. Keep the original holes on both sides.
    bronx = p.origin[1]>1000
    for i in range(24):
        if i in (3,4,17,18):
            continue
        a,b = tau*i/24,tau*(i+1)/24
        def edge(t,z):
            return (39.19*((1-t)*cos(a)+t*cos(b)),31.19*((1-t)*sin(a)+t*sin(b)),z)
        if bronx:
            p.line("ceramic",edge(0,14.67),edge(1,14.67),.22)
            for j in range(5):
                p.line("concrete",edge(j/5,13.41),edge(j/5,14.62),.184)
                p.line("ceramic",edge(j/5,14.31),edge((j+.5)/5,14.7),.133)
                p.line("ceramic",edge((j+.5)/5,14.7),edge((j+1)/5,14.31),.133)
        else:
            for t in (.12,.88):
                p.line("rust",edge(t,.07),edge(t,8.62),.91)
            pts = [edge(.5+.38*cos(j*tau/20),8.62+3.2*sin(j*tau/20)) for j in range(11)]
            for u,v in zip(pts,pts[1:]):
                p.line("rust",u,v,.91)


def _utility(p,kind):
    for i in range(3):
        y = -7.24+i*6.1
        _bay(p,(-14.51,y),(-4.79,y),7.37,8.097,6)
        for j in range(7):
            p.box("zinc",-14.51+j*1.62,y,7.88,.112,.174,1.27)
    if kind=="water":
        for x in (2,11):
            for u in (-.41,.41):
                p.line("steel",(x+u,.61,8.72),(x+u,.61,16.34),.094)
            for j in range(16):
                p.face("zinc",x,.57,8.99+.45*j,.83,.085)
            p.pipe("steel",(x,5,17.13),(x,5,17.66),.43)
    elif kind=="power":
        for x in (1.2,7.7):
            for i in range(7):
                p.face("zinc",x,-5.52,.6+.61*i,4.33,.123)
            p.box("ochre",x,-5.57,2.51,1.4,.08,1.36)
            p.face("ink",x,-5.638,2.79,.25,.62,.46)
            p.face("ink",x+.064,-5.642,2.31,.23,.58,.46)
            p.face("ink",x,-5.65,2.54,.52,.128)
    else:
        for i,h in enumerate((24,14.6,21)):
            x = .5+5.7*i
            for j in range(8):
                a = tau*j/8
                p.line("steel",(x+2.55*cos(a),8+2.55*sin(a),0),
                       (x+1.42*cos(a),8+1.42*sin(a),h),.102)


def _supply(p,kind):
    for s in (-1,1):
        if kind=="market":
            # Striped valances follow the existing two-sided awnings.
            for y in (-11.89,-5.89,.11):
                for i in range(-6,7):
                    z = 4.28-.191*abs(i)
                    p.face("canvas" if i%2 else "rust",s*9+i*.893,y,z,.893,.49)
                p.line("steel",(s*9,y,4.48),(s*9,y+.36,3.26),.115)
        elif kind=="depot":
            x = -6.6+s*5.8
            p.line("steel",(x,-4,7.32),(x,-6.86,6.29),.113)
            p.box("rubber",x,-4.14,1.09,.51,.48,2.14)
            for i in range(5):
                p.face("old_paint",x,-4.393,.36+i*.38,.38,.132,.71)
        else:
            for j in range(4):
                x = 9.61+s*(j+.53)*1.44
                p.line("rust",(x-.65*s,-6,5.82),(x+.65*s,-6,7.68-.624*j),.126)
            p.box("steel",9.61+s*5.91,-6.32,2.58,.43,.214,4.92)
    if kind=="depot":
        for j in range(13):
            p.face("zinc",-15.21+j*1.424,-3.39,8.46,.136,1.27)


def _field(p,kind):
    if kind=="quarantine":
        p.box("ink",-1.47,-4.64,2.62,3.21,.16,.58)
        p.sign("old_paint","CHECK   /   04",-1.47,-4.74,2.62,.297)
        for x in (-2.79,-.08):
            p.line("steel",(x,-4.5,2.26),(x,-5.07,3.13),.116)
    elif kind=="lookout":
        for i in range(4):
            z = 19.83-i*.58
            u = -(z-13.81)/7.19
            p.line("zinc",(u,-.76-.164*i,z),(u,.76+.164*i,z),.093)
        for s in (-1,1):
            p.line("rubber",(-.75,0,19.2),(s*2.54,1.23,14.18),.057)
            p.box("brass",s*2.22,-2.439,12.41,.226,.16,.528)
            p.face("warm" if s==1 else "dark",s*2.22,-2.53,12.45,.122,.24)
    else:
        for s in (-1,1):
            for x in (-3,3):
                p.line("rust",(x,s*2.46,.14),(x,s*2.46,.77),.101)
                p.line("canvas",(x,s*2.46,.77),(x,s*1.51,1.83),.075)
            p.line("steel",(-3,s*2.36,.28),(3,s*2.36,.28),.091)


def build(p,kind):
    if kind in ("station","cityhall"):
        _assembly(p,kind=="station")
    elif kind in ("hospital","school","police","shelter"):
        _public(p,kind)
    elif kind in ("power","water","waste"):
        _utility(p,kind)
    elif kind in ("market","depot","repairs"):
        _supply(p,kind)
    elif kind in ("camp","lookout","quarantine"):
        _field(p,kind)
    else:
        {"theatre":_theatre,"airport":_airport,"control_tower":_tower,
         "stadium":_stadium,"fire":_fire}[kind](p)
