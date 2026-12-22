"""Manhattan landmarks in compressed city metres. South is the public frontage."""
from math import cos, hypot, pi, sin, sqrt, tau
from random import Random

import ny_grand_halls


def _wall(a,b):
    dx,dy = b[0]-a[0],b[1]-a[1]
    length = hypot(dx,dy)
    u,v = dx/length,dy/length

    def p(s,z,out=0):
        return a[0]+s*u+out*v,a[1]+s*v-out*u,z
    return p,length


def _sheet(d,m,p,a,b,z,t,out):
    d.surface(m,[p(a,z,out),p(b,z,out),p(b,t,out),p(a,t,out)],[(0,1,2,3)])


def _rect(x,y,w,h):
    return [(x+i*w/2,y+j*h/2) for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]


def _solid(d,mat,ring,lo,hi):
    n = len(ring)
    d.surface(mat,[(x,y,z) for z in (lo,hi) for x,y in ring],
              [tuple(reversed(range(n))),tuple(range(n,2*n))]+
              [(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)])


def _shell(d,r,ring,lo,hi,rows,skin,style,breach=False):
    """Projected piers in front of a dark substrate. Leave torn bays open."""
    _solid(d,"ink",ring,lo,hi)
    pitch = (hi-lo)/rows
    for k,corner in enumerate(ring):
        p,length = _wall(corner,ring[(k+1)%len(ring)])
        n = max(1,round(length/(1.48 if style=="flatiron" else 1.32)))
        span = length/n
        hole = (n//3 if k%2 else 2*n//3) if breach and n>=6 else -20
        burnt = int(rows*(.39,.7,.56,.24)[k%4])
        for j in range(n+1):
            a = j*span
            thick = .39 if j%3==0 or j in (0,n) else .24
            out = .21 if thick>.3 else .15
            if hole-1<=j<=hole+1:
                for z,t in ((lo,lo+(burnt-1)*pitch),(lo+(burnt+2)*pitch,hi)):
                    if t-z>.01:
                        d.beam(skin,p(a,z,out),p(a,t,out),thick)
                d.beam("rust",p(a,lo+(burnt-1)*pitch,.21),
                       p(a+r.uniform(-.56,.53),lo+(burnt+1.92)*pitch,.53),.105)
            else:
                d.beam(skin,p(a,lo,out),p(a,hi,out),thick)
            if j==n:
                break
            b = a+span
            for i in range(rows):
                z = lo+i*pitch
                if abs(j-hole+.5)+abs(i-burnt)<2.6:
                    _sheet(d,"soot",p,a,b,z,z+pitch,.018)
                    d.beam("concrete_dark",p(a,z,.29),p(b,z-r.uniform(.01,.23),.43),.47,.17)
                    for _ in range(2):
                        u = r.uniform(a+.16,b-.16)
                        d.beam("rust",p(u,z+pitch,.23),p(u+.28,z+pitch*.37,.69),.046)
                    continue
                tint = r.random()
                mat = ("fault_warm" if tint<.004 else "soot" if tint<.092 else
                       "steel" if tint<.32 else "dark")
                _sheet(d,mat,p,a+.09,b-.09,z+.1,z+pitch-.08,.025)
                if hasattr(d,"tower_bay"):
                    d.tower_bay(p,k,j,n,a,b,z,pitch,hi,mat)
                border = skin if style=="flatiron" else "concrete_dark" if style=="chrysler" else "steel"
                _sheet(d,border,p,a,b,z,z+.24*pitch,.09)
                _sheet(d,"zinc",p,a+.08,b-.08,z+pitch*.69,z+pitch*.69+.055,.061)
                if style=="flatiron":
                    _sheet(d,"floor",p,a+.48*span,a+.52*span,z,z+pitch,.07)
                if tint<.092:
                    d.surface("grease",[p(a+.15,z+.13,.106),p(a+.45,z-r.random()*.75,.117),
                                       p(b-.12,z+.13,.106)],[(0,1,2)])
        if style=="flatiron" or style=="chrysler" and lo<29:
            for i in range(rows):
                z = lo+(i+.23)*pitch
                d.beam(skin,p(0,z,.21),p(length,z,.21),.29,.12)
        if length>6:
            for _ in range(3):
                a = r.uniform(0,length-2.8)
                d.surface("dune_sand",[p(a,hi,.41),p(a+1.15,hi-r.uniform(.36,1.43),.43),
                                          p(a+2.8,hi,.41)],[(0,1,2)])


def _tiers(d,r,x,y,kind,tiers):
    skin = "concrete" if kind=="empire" else "white"
    lo = 0
    for w,h,hi,rows in tiers:
        start = lo
        if not lo:
            ny_grand_halls.build(d,kind,x,y,_rect(x,y,w,h))
            start = 5
        _shell(d,r,_rect(x,y,w,h),start,hi,rows,skin,kind,rows>=12)
        for z,over,t,m in ((hi-.38,.41,.21,"steel"),(hi-.125,.54,.24,skin),
                           (hi+.025,.33,.059,"dune_sand")):
            d.block(m,(x,y,z),(w+over*2,h+over*2,t))
        lo = hi


def _empire(d,r,x,y):
    _tiers(d,r,x,y,"empire",[(30,19,14,4),(27,17.8,23,4),(24,16,32,4),
                             (21,14,45,6),(18.5,12.6,111,31),(15,11,119,4),
                             (12,9.8,126,3),(10,9,130,2),(8.3,7.4,134,2)])
    # Paired limestone fins on each long elevation rise through the setbacks.
    for s in (-1,1):
        for i in (-1,1):
            for j in range(3):
                d.block("white",(x+i*(4.08+j*.42),y+s*6.66,79-j*.5),
                        (.32,.64,68-j))
        for j in range(-6,7):
            d.block("zinc",(x+j*.63,y+s*4.41,130.49),(.082,.12,.95))
        d.block("zinc",(x,y+s*4.41,130.96),(8.3,.13,.11))
    for lo,hi,rad,mat in ((134,137,3.36,"concrete"),(137,147,2.09,"steel"),
                          (147,149,2.45,"zinc"),(149,152,1.72,"dark"),
                          (152,157,1.15,"zinc"),(157,168,.61,"steel"),
                          (168,175,.33,"zinc"),(175,180,.152,"rust")):
        d.tube(mat,(x,y,lo),(x,y,hi),rad,20)
    for i in range(12):
        a = tau*i/12
        p,q = cos(a),sin(a)
        d.beam("white",(x+p*2.12,y+q*2.12,137),(x+p*2.12,y+q*2.12,147),.23)
        if not i%3:
            d.beam("concrete",(x+p*3.9,y+q*3.9,133),(x+p*2.1,y+q*2.1,145),.82)
    for z in range(151,174,2):
        d.tube("dark" if z%4==1 else "zinc",(x,y,z),(x,y,z+.24),(177-z)*.066+.23,16)
    d.tube("fault_amber",(x,y,179.6),(x,y,180),.22)


def _eagle(d,x,y,s,t,z):
    # Radiator ornament profile swept along the corner diagonal.
    def pt(u,v,h):
        return x+(s*u-t*v)/sqrt(2),y+(t*u+s*v)/sqrt(2),z+h
    rings = [(0,1.03,0,1.17),(1.9,.67,.61,.85),(3.07,.51,.42,.63),
             (4.13,.23,.09,.32),(4.29,.092,-.61,.1)]
    for j,((a,w,h,b),(c,m,n,q)) in enumerate(zip(rings,rings[1:])):
        pts = [pt(u,r*cos(i*pi/4),v+f*sin(i*pi/4)) for u,r,v,f in
               ((a,w,h,b),(c,m,n,q)) for i in range(8)]
        d.surface("zinc" if j<2 else "white",pts,
                  [(i,(i+1)%8,(i+1)%8+8,i+8) for i in range(8)]+[tuple(range(8,16))])
    for side in (-1,1):
        d.tube("ink",pt(2.48,.51*side,.76),pt(2.48,.64*side,.76),.146)
        d.beam("white",pt(.24,.82*side,1.03),pt(3.04,.5*side,.81),.16)
        for i in range(4):
            d.beam("steel",pt(.29,.91*side,.67-i*.28),pt(1.79,.65*side,.83-i*.26),.11)


def _chrysler(d,r,x,y):
    _tiers(d,r,x,y,"chrysler",[(29,19,19,6),(24.5,17.9,29,5),(20,16.5,41,5),
                               (15.6,14.6,92,24),(14.8,14,99,3),(13.6,13.6,104,2)])
    for s in (-1,1):
        for t in (-1,1):
            _eagle(d,x+s*6.94,y+t*6.6,s,t,96)
    # Seven nested stainless-steel sunbursts. Each arch runs back into the
    # following course, with a separate lip and triangular radial lights.
    for k in range(7):
        rad = 6.95-.76*k
        base = 103+k*4.73
        rise = rad*1.29
        d.block("steel",(x,y,base+.67),(2*rad-.17,2*rad-.17,3.35))
        for u,v in ((0,-1),(1,0),(0,1),(-1,0)):
            def p(a,scale=1,off=0):
                s = rad*cos(a)*scale
                return x+u*(rad+off)-v*s,y+v*(rad+off)+u*s,base+rise*sin(a)*scale
            count = 13-k
            for i in range(count):
                a,b = pi*i/count,pi*(i+1)/count
                d.surface("zinc" if i%3 else "white",
                          [p(0,0),p(a),p(b),p(a,1,-rad),p(b,1,-rad)],
                          [(0,1,2),(2,1,3,4)])
                d.surface("ink" if k or i!=6 else "fault_warm",
                          [p(a+.022,.92,.035),p(b-.022,.92,.035),p((a+b)/2,.53,.035)],
                          [(0,1,2)])
                if hasattr(d,"crown_light"):
                    d.crown_light(p,a,b,k,i)
                for f,m in ((.99,"white"),(.94,"steel"),(.47,"zinc")):
                    d.beam(m,p(a,f,.069),p(b,f,.069),.087)
                d.beam("white",p(a,.52,.056),p(a,.97,.056),.068)
    for z,t,rad in ((134,139,1.27),(139,143,.73),(143,147,.42),(147,154,.155)):
        d.tube("zinc",(x,y,z),(x,y,t),rad,12)
    d.tube("fault_warm",(x,y,153.65),(x,y,154),.2)


def _wtc(d,r,x,y):
    # Four standing and four inverted triangular planes meet on diagonal
    # seams. The parapet is a square rotated 45 degrees from the plaza.
    a = 9.65
    base = _rect(x,y,a*2,a*2)
    top = [(x,y-a),(x+a,y),(x,y+a),(x-a,y)]
    d.block("dark",(x,y,11.5),(2*a,2*a,13))
    ny_grand_halls.build(d,"wtc",x,y,base)
    for j in range(4):
        p,length = _wall(base[j],base[(j+1)%4])
        for i in range(41):
            u = length*i/40
            d.beam("steel" if i%3 else "zinc",p(u,5,.19),p(u,18,.19),.16,.28)
        for z in range(6,19,3):
            d.beam("zinc",p(0,z,.28),p(length,z,.28),.14)
        for inverted in (False,True):
            left,right = (base[j],base[(j+1)%4]) if not inverted else (top[j-1],top[j])
            apex = base[j] if inverted else top[j]
            def at(s,t):
                return (*(apex[q]*t+(left[q]*(1-s)+right[q]*s)*(1-t)
                          for q in (0,1)),136-118*t if inverted else 18+118*t)
            mat = "steel" if inverted else "blue"
            d.surface(mat,[at(0,0),at(1,0),at(0,1)],[(2,1,0) if inverted else (0,1,2)])
            if hasattr(d,"curtain_row"):
                d.curtain_row(at,inverted,0,round(_wall(left,right)[1]/.94),[])
            for f in range(1,56):
                t = f/56
                l,b = at(0,t),at(1,t)
                d.beam("dark" if f%8 else "zinc",l,b,.095,.14)
                panel,n = _wall(l,b)
                n = max(1,round(n/.94))
                missing = []
                for k in range(n):
                    v = r.random()
                    broken = (abs(k-n*.45)+abs(f-18)<3.1 and (j+inverted)%2==0)
                    if broken:
                        missing.append(k)
                    if v>.29 and not broken:
                        continue
                    m = "soot" if broken else "ink" if v<.051 else "dark" if v<.127 else "steel" if not inverted else "blue"
                    pts = []
                    for s,t0 in ((k,t),(k+1,t),(k+1,t+.016),(k,t+.016)):
                        px,py,pz = at(s/n,t0)
                        pts.append((px+(px-x)*.004,py+(py-y)*.004,pz))
                    d.surface(m,pts,[(3,2,1,0) if inverted else (0,1,2,3)])
                    if broken and k%2:
                        px,py,pz = pts[0]
                        d.beam("rust",pts[2],(px+.38,py-.49,pz-.56),.08)
                if hasattr(d,"curtain_row"):
                    d.curtain_row(at,inverted,f,n,missing)
            for k in range(1,18):
                d.beam("steel" if not inverted else "zinc",at(k/18,0),at(k/18,.98),.059)
            d.beam("enamel",at(0,0),at(0,1),.24)
    _solid(d,"ink",top,136,138)
    for k in range(4):
        p,length = _wall(top[k],top[(k+1)%4])
        for j in range(7):
            z = 136.15+j*.29
            d.beam("zinc",p(0,z,.06),p(length,z,.06),.12)
    for z,rad in ((138,5.53),(140,4.76),(142,3.92)):
        d.tube("steel",(x,y,z),(x,y,z+.36),rad,24)
        for k in range(12):
            d.beam("zinc",(x+rad*cos(k*pi/6),y+rad*sin(k*pi/6),z),(x,y,z+3),.12)
    for z,t,rad in ((138,151,1.07),(151,161,.74),(161,173,.49),(173,179,.19)):
        d.tube("zinc",(x,y,z),(x,y,t),rad,12)
        for k in range(3):
            a = z+(t-z)*k/3
            d.tube("steel",(x,y,a),(x,y,a+.31),rad*1.33,12)
    for k in range(8):
        d.beam("steel",(x+6.35*cos(k*pi/4),y+6.35*sin(k*pi/4),138),(x,y,155),.084)
    d.tube("fault_warm",(x,y,178.6),(x,y,179),.24)


def _flatiron(d,r,x,y):
    # Rounded prow and two converging street fronts with a Romanesque attic.
    def plan(extra):
        return [(x+(2.43+extra)*sin(i*pi/12),y-6.84-(2.43+extra)*cos(i*pi/12))
                for i in range(-4,5)]+[(x+11.68+extra,y+10.82+extra),
                                       (x-11.68-extra,y+10.82+extra)]
    ring = plan(0)
    ny_grand_halls.build(d,"flatiron",x,y,ring)
    for lo,hi,n in ((5,12,3),(12,39,12),(39,44,2),(44,49,2)):
        _shell(d,r,ring,lo,hi,n,"concrete","flatiron",n>6)
        for z,t,off,mat in ((hi-.5,.34,.4,"concrete_dark"),(hi-.16,.21,.61,"paper"),
                           (hi+.05,.07,.58,"dune_sand")):
            _solid(d,mat,plan(off),z,z+t)
    for i in (8,9,10):
        p,n = _wall(ring[i],ring[(i+1)%len(ring)])
        count = round(n/1.48)
        for j in range(count):
            u = n*(j+.5)/count
            for k in range(6):
                def arch(l):
                    return p(u+.61*cos(l*pi/6),47.31+.88*sin(l*pi/6),.38)
                d.beam("paper",arch(k),arch(k+1),.18)
            d.beam("concrete",p(u,48.52,.2),p(u,48.95,.86),.26)
    _solid(d,"floor",plan(.9),49.14,49.65)
    _solid(d,"dune_sand",plan(.83),49.65,49.74)
    for i,a in enumerate(ring):
        p,n = _wall(a,ring[(i+1)%len(ring)])
        d.beam("concrete",p(0,50.07),p(n,50.07),.36,.82)
    d.block("steel",(x,y+5,50.21),(5.3,3.9,1.52))


def build(d,rng,district,x,y,w,h,kind):
    """The four reserved lots have at least 34 x 26 m of clear frontage."""
    recipe = {"empire":_empire,"chrysler":_chrysler,"wtc":_wtc,"flatiron":_flatiron}
    recipe[kind](d,Random("ash-farm/"+kind),x,y)
