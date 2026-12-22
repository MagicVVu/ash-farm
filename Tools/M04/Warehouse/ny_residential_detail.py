"""Near-field residential trim in the unrotated lot frame, in metres.

The builders pass the actual eave profiles, including irregular roof pitches
and concave courtyards. All variation is local to the fittings.
"""
from math import dist, hypot
from random import Random


def _face(d,mat,y,outline,back=False):
    face = tuple(range(len(outline)))
    d.surface(mat,[(x,y,z) for x,z in outline],[face[::-1] if back else face])


def _strip(d,mat,y,l,r,low,high,back=False):
    _face(d,mat,y,[(l,low),(r,low),(r,high),(l,high)],back)


def parapet(d,plan,z,trim):
    """Mitred coping around light wells, clipped corners and terrace returns."""
    def normal(a,b):
        w = hypot(b[0]-a[0],b[1]-a[1])
        return (b[1]-a[1])/w,(a[0]-b[0])/w

    offsets = []
    for i,b in enumerate(plan):
        u,v = normal(plan[i-1],b)
        p,q = normal(b,plan[(i+1)%len(plan)])
        scale = 1/(1+u*p+v*q)
        offsets.append(((u+p)*scale,(v+q)*scale))
    height = Random(round(plan[0][0]*59+plan[0][1]*37)).uniform(.32,.59)
    # Continuous bends instead of a row of overlapping box ends. Only the
    # upward-facing cap and two exposed sides need faces.
    def ring(offset,dz):
        return [(x+offset*u,y+offset*v,z+dz) for (x,y),(u,v) in zip(plan,offsets)]
    n = len(plan)
    bottom,lip,top,inner,heel = (ring(.065,-.022),ring(.065,height-.096),
                               ring(.065,height),ring(-.2,height),ring(-.2,-.022))
    faces = [(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
    d.surface(trim,bottom+lip,faces)
    d.surface("zinc" if trim=="steel" else "concrete",lip+top,faces)
    d.surface("floor",top+inner,faces)
    d.surface("concrete_dark",inner+heel,faces)


def _bracket(d,mat,x,front,z,w):
    # A tapered, folded support seen in profile from along the street.
    pts = [(x+off,front-v,z+t) for off in (-w,w) for v,t in
           ((.08,-.80),(.29,-.80),(.54,-.36),(.08,-.36))]
    d.surface(mat,pts,[(0,1,2,3),(7,6,5,4),(0,4,5,1),(1,5,6,2)])
    _strip(d,"steel",front-.326,x-w,x+w,z-.784,z-.744)


def cornice(d,group,x,y,w,h,z,historic):
    """A continuous eave at the top of the occupied street wall."""
    front = y-h/2
    l,r = x-w/2,x+w/2
    wear = Random(round(x*63+y*311))
    stone = wear.choice(("sandstone","concrete","concrete_dark"))
    d.block("steel",(x,front-.243,z-.33),(w+.13,.486,.147))
    d.block(stone,(x,front-.28,z-.166),(w+.16,.56,.182))
    d.block("zinc",(x,front-.33,z-.062),(w+.18,.57,.064))
    for s in (-1,1):
        d.block(stone,(x+s*(w/2+.102),y,z-.171),(.249,h,.207))
    d.block("steel",(x,y+h/2+.205,z-.132),(w+.43,.24,.19))
    bays = 4 if historic else max(2,round(w/4.6))
    if group=="NY_Bronx" and not historic:
        # Grand Concourse brick ribs rise along existing window piers.
        # Each rib terminates in a stepped terra-cotta cap and chevrons.
        for i in range(1,bays):
            if bays>5 and i not in (1,bays-1,bays//2):
                continue
            u = l+i*w/bays
            d.block(stone,(u,front-.146,(z+3.76)/2),(.63,.21,z-3.76))
            for s in (-1,1):
                _strip(d,"rust",front-.264,u+s*.203-.056,u+s*.203+.056,3.82,z-.37)
            d.block("sandstone",(u,front-.396,z-.292),(.8,.524,1.02))
            d.block("concrete",(u,front-.433,z+.206),(.52,.427,.4))
            for t in (-.46,-.19):
                for s in (-1,1):
                    pts = [(u,z+t),(u+s*.34,z+t+.2),(u+s*.34,z+t+.292),(u,z+t+.092)]
                    _face(d,"dark",front-.673,pts[::s])
        return

    # Italianate pressed-metal cornices, alternating consoles and recessed
    # frieze panels. Recover a few bare patches where brackets have fallen.
    count = max(4,round(w/wear.uniform(1.3,1.94)))
    step = (w-.68)/count
    mat = wear.choice(("rust","grease","steel"))
    for i in range(count+1):
        u = l+.34+i*step
        if i in (0,count) or wear.random()>.1:
            _bracket(d,mat,u,front,z,.135 if i in (0,count) else .092)
        if i<count:
            _strip(d,"grease",front-.207,u+.2,u+step-.2,z-.712,z-.446)
            _strip(d,stone,front-.22,u+.268,u+step-.268,z-.675,z-.493)
    if group=="NY_Harlem":
        for i in range(bays):
            u = l+(i+.5)*w/bays
            # Flared keystones are entirely above the last window band.
            _face(d,"concrete",front-.238,[(u-.158,z-.89),(u+.158,z-.89),
                                         (u+.27,z-.429),(u-.27,z-.429)])


def _courses(d,a,b,c,f,step=1.1,patch=False):
    """Weathered joints across a planar roof, ordered anticlockwise from above."""
    n = max(2,round(min(dist(a,f),dist(b,c))/step))
    def at(p,q,i):
        x,y,z = (u+(v-u)*i/n for u,v in zip(p,q))
        return x,y,z+.023
    for i in range(1,n):
        d.surface("grease",[at(a,f,i),at(b,c,i),at(b,c,i+.052),at(a,f,i+.052)],
                  [(0,1,2,3)])
    if patch and n>=4:
        # A replacement panel nailed over missing courses. Bilinear sampling
        # keeps the whole patch inside the original trapezoid, even on hips.
        wear = Random(round(187*a[0]+991*a[1]+57*c[2]))
        for i in wear.sample(range(1,n-1),min(3,n//3)):
            u = wear.uniform(.08,.73)
            run = wear.uniform(.067,.176)
            mat = wear.choice(("concrete_dark","rust","steel","dark"))
            def point(s,t):
                l,r = at(a,f,t+i),at(b,c,t+i)
                return tuple(v+(w-v)*(u+s*run) for v,w in zip(l,r))
            d.surface(mat,[point(0,.065),point(1,.065),point(.94,.97),point(.025,.97)],
                      [(0,1,2,3)])


def mansard(d,x,y,w,h,z,rise,bays):
    """Folded roof seams and projecting pediments over the existing dormers."""
    def ring(inset,t):
        return [(x+s*(w/2-inset),y+k*(h/2-inset),t)
                for s,k in ((-1,-1),(1,-1),(1,1),(-1,1))]
    foot,head = ring(0,z),ring(1.7,z+rise)
    for i in range(4):
        _courses(d,foot[i-1],foot[i],head[i],head[i-1],.61)
        d.beam("zinc",foot[i],head[i],.091)
    front = y-h/2
    for i in range(bays):
        u = x+w*((i+.5)/bays-.5)
        bottom = z+2.075
        # The front of the existing metal hood projects 18.5 cm.
        roof = [(u-.936,bottom),(u,bottom+.432),(u+.936,bottom)]
        _face(d,"concrete",front-.167,roof[::-1])
        _face(d,"dark",front-.179,[(u-.57,bottom+.042),(u+.57,bottom+.042),
                                  (u,bottom+.311)])
        for (l,t),(r,k) in zip(roof,roof[1:]):
            d.surface("zinc",[(l,front-.214,t),(r,front-.214,k),
                              (r,front+1.436,k),(l,front+1.436,t)],[(0,1,2,3)])
        for s in (-1,1):
            _strip(d,"concrete",front-.053,u+s*.676-.051,u+s*.676+.051,z+.24,z+1.94)
            _strip(d,"zinc",front-.047,u+s*.295-.028,u+s*.295+.028,z+.35,z+1.73)
        _strip(d,"zinc",front-.104,u-.61,u+.61,z+1.17,z+1.248)

    # Smaller flat-headed dormers on the yard side. The cheeks terminate
    # exactly on the pitched sheet, leaving the whole attic volume closed.
    rear = y+h/2
    for i in range(0,bays,2):
        u = x+w*((i+.5)/bays-.5)
        top = z+1.659
        tail = rear-1.7*1.659/rise
        pts = [(v,t,k) for v in (u-.79,u+.79)
               for t,k in ((rear,z),(rear,top),(tail,top))]
        d.surface("concrete",pts,[(0,1,4,3),(0,2,1),(3,4,5)])
        d.block("steel",(u,(rear+tail)/2,top),(1.84,rear-tail+.32,.138))
        _strip(d,"ink",rear+.022,u-.612,u+.612,z+.21,top-.145,True)
        _strip(d,"zinc",rear+.042,u-.04,u+.04,z+.224,top-.14,True)
        _strip(d,"zinc",rear+.056,u-.62,u+.62,z+.916,z+.99,True)
        if hasattr(d.s,"glazing") and i%4!=2:
            from ny_glazing import window
            for low,high in ((z+.21,z+.953),(z+.953,top-.145)):
                window(d,[(u+dx,rear+.062,t) for dx,t in
                          ((.612,low),(-.612,low),(-.612,high),(.612,high))],2,1,3)
        if i%4==2:
            _face(d,"wood",rear+.076,[(u-.7,z+.29),(u+.7,z+1.12),
                                       (u+.7,z+1.33),(u-.7,z+.5)],True)


def gable(d,profile,front,back,glazed):
    """Match both ends of the gambrel, gable or workshop tooth to the rake."""
    left,z = profile[0]
    right = profile[-1][0]
    x,peak = max(profile,key=lambda p:p[1])
    for (a,t),(b,k) in zip(profile,profile[1:]):
        if glazed and k<t:
            continue
        _courses(d,(a,back,t),(a,front,t),(b,front,k),(b,back,k),.78,patch=True)
    for rear in (False,True):
        side = 1 if rear else -1
        v = (back if rear else front)+side*.058
        if glazed:
            # Vent bank below each glazed sawtooth. The long wall tapers
            # towards the left, so keep the grille near the peak.
            a,b = left+(x-left)*.49,left+(x-left)*.94
            _strip(d,"ink",v,a,b,z+.107,z+.379*(peak-z),rear)
            for i in range(1,4):
                t = z+.066+(peak-z)*i*.078
                _strip(d,"rust",v+side*.024,a,b,t,t+.058,rear)
            continue
        # Forest Hills timber infill. Preserve the complete attic light in
        # the central bay, even when the ridge is asymmetrical.
        _strip(d,"grease",v,left+.24,right-.24,z,z+.146,rear)
        for (a,t),(b,k) in zip(profile,profile[1:]):
            if b==x or a==x:
                sign = 1 if a==x else -1
                run = abs((b if a==x else a)-x)
                n = max(2,round(run/1.46))
                for i in range(1,n):
                    u = x+sign*i*run/n
                    if abs(u-x)<1.37 and not rear:
                        continue
                    height = t+(k-t)*(u-a)/(b-a)
                    _strip(d,"grease",v,u-.074,u+.074,z+.136,height-.075,rear)
            u = a+.51*(b-a)
            stop = b-.23 if b<x or a==x else a+.23
            if abs(stop-x)<1.43 or abs(u-x)<1.43:
                continue
            top = (t+k)*.5-.08
            _face(d,"grease",v+side*.021,[(stop-.098,z+.118),(stop+.098,z+.118),
                                         (u+.098,top),(u-.098,top)],rear)
        if rear:
            _strip(d,"dark",v+side*.013,x-.635,x+.635,z+.29,z+.51*(peak-z),True)
            for i in range(1,5):
                h = z+.22+(.51*(peak-z)-.22)*i/5
                _strip(d,"wood",v+side*.028,x-.64,x+.64,h,h+.064,True)
        else:
            d.block("wood",(x,v,z+.481+min(1.49,.41*(peak-z))),(2.62,.27,.15))


def hip(d,corners,left,right,x,y,low,high):
    a,b,c,e = corners
    for start,end,p,q in ((a,b,right,left),(c,e,left,right)):
        _courses(d,start,end,p,q,.75,patch=True)
    for start,end,p in ((b,c,right),(e,a,left)):
        # Terminate the last course before the triangular hip apex.
        def near(v):
            return tuple(.91*u+.09*w for u,w in zip(p,v))
        _courses(d,start,end,near(end),near(start),.75)
    d.block("wood",(x,y-.06,high),(2.95,.3,.136))
    for s in (-1,1):
        d.block("grease",(x+s*1.092,y-.039,(low+high)/2),(.164,.126,high-low))
        _strip(d,"zinc",y-.086,x+s*.411-.025,x+s*.411+.025,low+.277,high-.281)
        d.beam("steel",(x+s*1.11,y-.185,high-.059),(x+s*1.11,y-.051,high-.535),.09)


def stack(d,x,y,z):
    """Projecting brick courses, cap flashing and two clay pots."""
    d.block("shale",(x,y,z-.284),(.946,.803,.147))
    d.block("steel",(x,y,z-.447),(.902,.794,.074))
    for s in (-1,1):
        u = x+s*.188
        height = z+.39+.045*s
        d.block("sandstone",(u,y,(z+height)/2),(.261,.308,height-z))
        d.block("rust",(u,y,height-.025),(.322,.355,.094))
        d.surface("fissure",[(u+i*.102,y+j*.126,height+.029)
                             for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))],[(0,1,2,3)])
