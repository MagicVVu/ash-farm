"""Drought-era New York ruins. The old Starport asset is now only the 04 approach.

Coordinates are local metres, y north, with a single transform for Blender and UE.
Build distinct meshes so districts can be culled and edited independently.
"""
from math import cos, hypot, radians, sin, tau
from random import Random

import ny_plan as plan
from station_geometry import Station


class District:
    class _Turned(Station):
        """Rotate finished primitives, including vertical beams' cross sections.

        Box, beam and cylinder tessellation all end in prism. Forwarding the
        rotated vertices there also covers the clearance and habitat surveys.
        """
        def __init__(self, target, x, y, yaw):
            self.target = target
            self.origin = plan.world(x,y)[:2]
            self.c,self.s = cos(radians(yaw)),sin(radians(yaw))

        def turn(self, p, origin):
            x,y = origin
            u,v = p[0]-x,p[1]-y
            return x+self.c*u-self.s*v, y+self.s*u+self.c*v, p[2]

        def prism(self,group,mat,verts,faces):
            self.target.prism(group,mat,[self.turn(p,self.origin) for p in verts],faces)

    def __init__(self,s,name):
        self.s,self.group = s,name
        self.lot = None
        self.center = None
        self.yaw = 0
        self.mesh = s

    def orient(self,x,y,yaw):
        """Use the building's absolute counterclockwise yaw about its centre."""
        self.center = x,y
        self.yaw = yaw
        self.mesh = self._Turned(self.s,x,y,yaw) if yaw else self.s

    def point(self,p):
        """Return an oriented survey point in local city metres."""
        return self.mesh.turn(p,self.center) if self.yaw else p

    def entry(self, kind, *points):
        """Record the actual doorway and route in the same frame as its mesh."""
        if hasattr(self.s, "doorways"):
            self.s.doorways.append((self.group, self.lot, kind, tuple(map(self.point,points))))

    def block(self,mat,p,size,rot=(0,0,0),bevel=0):
        self.mesh.box(self.group,mat,plan.world(*p),tuple(v*100 for v in size),bevel*100,rot)

    def beam(self,mat,a,b,width,depth=None):
        self.mesh.beam(self.group,mat,plan.world(*a),plan.world(*b),width*100,
                       depth*100 if depth is not None else None)

    def tube(self,mat,a,b,radius,sides=8):
        self.mesh.cyl(self.group,mat,plan.world(*a),plan.world(*b),radius*100,sides)

    def surface(self,mat,verts,faces):
        self.mesh.prism(self.group,mat,[plan.world(*p) for p in verts],faces)

    def sign(self,mat,text,p,height,face="front"):
        self.s.text(self.group,mat,text,plan.world(*self.point(p)),height*100,face,self.yaw)

    def strip(self,mat,a,b,w):
        """Flush pavement or paint. The tops follow the exact gradient at both ends."""
        dx,dy = b[0]-a[0],b[1]-a[1]
        k = w/(2*hypot(dx,dy))
        self.surface(mat,[(x-t*dy*k,y+t*dx*k,z) for (x,y,z),t in
                          ((a,-1),(b,-1),(b,1),(a,1))],[(0,1,2,3)])


def approach(s):
    # The causeway covers the ridge with 18 m of spare headroom at its crest.
    d = District(s,"Starport")
    x = 14*plan.DX
    points = [(a/100-plan.ORIGIN[1],b/100-plan.ORIGIN[2]) for _,a,b in plan.APPROACH[1:]]
    # Stop the guardrails at the outside curb of the first cross street.
    points[-1] = (points[-1][0]-6,points[-1][1])
    for n,((y,z),(v,t)) in enumerate(zip(points,points[1:])):
        d.strip("tarmac",(x,y,z),(x,v,t),11)
        d.beam("concrete_dark",(x,y,z-.52),(x,v,t-.52),10.9,.91)
        for side in (-1,1):
            u = x+side*5.23
            d.beam("concrete",(u,y,z+.23),(u,v,t+.23),.44,.64)
            d.beam("rust",(u,y,z+.92),(u,v,t+.92),.19,.19)
            d.strip("old_paint",(x+side*3.52,y,z+.032),(x+side*3.52,v,t+.032),.16)
            count = max(1,round((v-y)/8))
            for i in range(count):
                j,l = y+(v-y)*i/count,z+(t-z)*i/count
                d.block("steel",(u,j,l+.58),(.19,.22,1.12))
                d.block("amber_arc",(u,j,l+1.16),(.19,.2,.13))
                if not i%3 and n:
                    d.block("rust",(u,j,l+3.42),(.16,.19,6.8))
                    d.beam("steel",(u,j,l+6.8),(u-side*2,j,l+7.35),.13)
                    d.block("warm",(u-side*2,j,l+7.27),(1,.31,.12))
                    d.block("concrete_dark",(x+side*3.2,j,l/2-54),(1.5,2.3,l+107))
        for i in range(2,round(v-y)-2,8):
            d.strip("paper",(x,y+i,z+(t-z)*i/(v-y)+.026),
                    (x,y+i+3,z+(t-z)*(i+3)/(v-y)+.026),.155)
    for y,z,word,sub in ((-937,-93.15,"04    /    NEW YORK","CITY GATE    .    370 M"),
                         (-584,0,"B R O O K L Y N","SOUTH YARD    /    SOUTH")):
        for sign in (-1,1):
            d.block("rust",(x+sign*4.78,y,z+3.82),(.32,.38,8.1))
            d.beam("steel",(x+sign*4.78,y,z+4.5),(x+sign*2.72,y,z+6.5),.21)
        d.block("dark",(x,y,z+7.45),(10.3,.48,2.19))
        d.block("patina",(x,y-.26,z+7.47),(9.98,.12,1.91))
        d.sign("enamel",word,(x,y-.34,z+7.78),.61)
        d.sign("paper",sub,(x,y-.34,z+6.98),.37)
        d.sign("old_paint","04   /   BASIN",(x,y+.28,z+7.43),.52,"back")
        for a in (-3.9,0,3.9):
            d.block("warm",(x+a,y-.34,z+8.55),(1.03,.2,.12))
    # Abandoned quarantine cabins on the graded basin floor. A reception
    # counter separates the sampling line from the old shortwave sets.
    for side in (-1,1):
        u,y,z = x+side*10,-936,-93.2
        d.block("floor",(u,y-.98,z+.025),(6.7,11,.10))
        d.block("concrete_dark",(u,y,z+3),(6.7,9,.32))
        d.block("concrete_dark",(u,y+4.36,z+1.43),(6.7,.28,2.94))
        for k in (-1,1):
            d.block("concrete_dark",(u+k*3.22,y,z+.73),(.26,9,1.5))
            for off in (-4.33,-1.7,1.7,4.33):
                d.block("steel",(u+k*3.22,y+off,z+2.14),(.25,.2,1.48))
            d.beam("wood",(u+k*3.24,y+1.6,z+1.5),(u+k*3.24,y+4.25,z+2.52),.18,.18)
        for dx,w in ((-1.43,3.84),(2.96,.78)):
            d.block("concrete_dark",(u+dx,y-4.37,z+1.43),(w,.26,2.94))
            d.block("yellow",(u+dx,y-4.55,z+1.34),(w,.12,.21))
        d.block("rust",(u+1.53,y-4.38,z+2.74),(2.1,.32,.34))
        d.block("warm",(u+1.53,y-4.57,z+2.71),(1.45,.09,.075))
        d.block("painted",(u-1.05,y-.67,z+.62),(3.43,.91,1.11))
        d.block("steel",(u-1.05,y-.67,z+1.22),(3.67,1.02,.10))
        for i in range(3):
            d.block("paper",(u-2+i*.6,y-.86,z+1.29),(.39,.3,.026),rot=(0,0,17*i))
            d.block("dark",(u-1.68+i*1.06,y+3.47,z+.96),(.94,1.16,1.78))
            for j in range(5):
                d.block("steel",(u-1.68+i*1.06,y+2.88,z+.36+j*.3),(.87,.045,.245))
                d.block("amber_arc" if i==j else "ink",(u-1.91+i*1.06,y+2.84,z+.36+j*.3),(.22,.04,.05))
        d.sign("paper","ISOLATION  /  04",(u-.63,y+4.19,z+2.25),.32)
        d.block("rust",(u,y,z+3.3),(7.65,10,.45),rot=(0,side*2,0))
        d.sign("paper","QUARANTINE",(u-1.4,y-4.59,z+.81),.39)
        d.tube("steel",(u,y,z+3.3),(u,y,z+10),.12)
        d.block("signal",(u,y,z+10.1),(.27,.27,.35))
        d.entry("quarantine",*((u+1.53,y+dy,z+.075) for dy in (-6.1,-4.5,1)))


def _span(d,name,a,b,style):
    if style=="gothic":
        import ny_brooklyn
        return ny_brooklyn.bridge(d,a,b)
    x,y = plan.metres(a)
    u,v = plan.metres(b)
    length = hypot(u-x,v-y)
    def p(s,t,z):
        return (x+s,y+t,z) if u!=x else (x-t,y+s,z)
    def girder(mat,lo,hi,w,depth=None):
        d.beam(mat,p(*lo),p(*hi),w,depth)
    def box(mat,s,t,z,l,w,h):
        d.block(mat,p(s,t,z),(l,w,h) if u!=x else (w,l,h))
    # Towers sit outside the lanes. Keep a clear slot for elevated passenger rail.
    skin = "painted" if style=="steel" else "rust"
    high = 54 if length>220 else 34
    inset = length*.215
    for s in (inset,length-inset):
        for side in (-1,1):
            t = side*5.85
            box("shale",s,t,-5,8.8,4.35,9.9)
            if style!="truss":
                box(skin,s,t,high/2,2.35,2,high)
                for z in (1,high*.54,high-4,high):
                    box("steel",s,t,z,2.7,2.5,1.3)
                box("signal",s,t,high+1,.38,.42,.69)
                for k in (-1,1):
                    girder("rust",(s+k*1.3,t,2),(s+k*.92,t,high),.29)
        if style!="truss":
            box(skin,s,0,high-2,2.3,13.8,5)
            for sign in (-1,1):
                girder("steel",(s,sign*5.6,high-13),(s,-sign*5.6,high-4),1.18)
    # Underslung deck. Abutment cross streets have full width at both ends.
    box("tarmac",length/2,0,-.536,length-12,12,1.07)
    box("concrete_dark",length/2,0,-1.56,length-12,10.1,1.05)
    for side in (-1,1):
        t = side*5.74
        girder("rust",(6,t,-.77),(length-6,t,-.77),.49,.89)
        girder("concrete",(6,t,.3),(length-6,t,.3),.53,.67)
        girder("steel",(6,t,1.12),(length-6,t,1.12),.14)
        d.strip("old_paint",p(6,side*3.77,.03),p(length-6,side*3.77,.03),.18)
        for i in range(7,int(length)-6,6):
            box("steel",i,t,.71,.16,.2,1.17)
            if i%18==7:
                box("fault_amber" if (i//18)%3==1 else "amber_arc",i,t,1.36,.27,.35,.24)
        if style=="truss":
            count = max(6,round(length/6))
            def top(f):
                return 3+11*max(0,1-min(abs(f-.215),abs(f-.785))/.31)
            for i in range(count):
                r,q=i/count,(i+1)/count
                s,e=6+r*(length-12),6+q*(length-12)
                girder("steel",(s,t,top(r)),(e,t,top(q)),.52)
                girder("rust",(s,t,0 if i%2 else top(r)),(e,t,top(q) if i%2 else 0),.36)
                girder("steel",(s,t,0),(s,t,top(r)),.29)
        else:
            for l,r,k in ((6,inset,0),(inset,length-inset,1),(length-inset,length-6,2)):
                def cable(i):
                    f=i/count
                    z=(1-(4*f*(1-f))*.74 if k==1 else (f if k==0 else 1-f))
                    return l+(r-l)*f,t,1+z*(high-1)
                count = max(6,round((r-l)/4.5))
                for i in range(count):
                    s,_,z=cable(i)
                    girder("steel",cable(i),cable(i+1),.36)
                    if i:
                        girder("rust",(s,t,.45),(s,t,z),.107)
    for s in range(8,int(length)-9,9):
        d.strip("paper",p(s,0,.025),p(s+4,0,.025),.22)
    # Both directions can read the span name from their approach.
    if style!="truss":
        for sign in (1,-1):
            d.sign("paper",name.upper(),p(inset-sign*1.21,0,high-3.9),
                   .95,("left" if sign==1 else "right") if u!=x else ("front" if sign==1 else "back"))


def _wreck(d,r,x,y,horizontal):
    # Burned-out taxis, some still wearing the yellow enamel of the door panels.
    def block(mat,a,b,z,l,w,h,rot=0):
        if horizontal:
            d.block(mat,(x+a,y+b,z),(l,w,h),rot=(0,0,rot))
        else:
            d.block(mat,(x-b,y+a,z),(w,l,h),rot=(0,0,rot))
    colour = r.choice(("yellow","oxblood","rust","concrete_dark","old_paint"))
    block("rubber",0,0,.32,3.6,1.72,.48)
    block(colour,0,0,.64,4.39,1.84,.51)
    block("ink",-.13,0,1.1,2.42,1.69,.57)
    block("rust",-.13,0,1.42,2.44,1.73,.13,r.uniform(-7,6))
    block("steel",2.23,0,.51,.16,1.73,.15)
    for t in (-.73,.73):
        block("ceramic",2.2,t,.79,.08,.31,.15)
        block("rust",0,t*1.16,1.1,.15,.09,.6)
    if r.random()<.5:
        block("dark",-.14,0,1.62,.49,.64,.24)
        block("old_paint",-.11,0,1.74,.46,.63,.06)


def _furniture(d,r,a,b,stations):
    x,y=plan.metres(a)
    u,v=plan.metres(b)
    horizontal = x!=u
    length = plan.DX if horizontal else plan.DY
    def p(s,t,z):
        return (x+s,y+t,z) if horizontal else (x+t,y+s,z)
    # Mark worn double yellows on through routes and crossing stripes on major intersections.
    main = (a[1] in (-6,3,5,9,15,17,21,35) if horizontal else a[0] in (2,5,6,14,20,24))
    if main:
        for t in (-.16,.16):
            d.strip("old_paint",p(6,t,.031),p(length-6,t,.031),.095)
        for s in (6.91,length-7.12):
            for k in range(-3,4):
                if r.random()<.91:
                    d.strip("paper",p(s-.8,k*1.24,.038),p(s+.8,k*1.24,.038),.48)
    elif r.random()<.66:
        for s in range(8,length-8,9):
            d.strip("ceramic",p(s,0,.024),p(s+3,0,.024),.14)
    if ((a[0]+b[0])/2,(a[1]+b[1])/2) in stations:
        return
    if 4<=a[1]<=20 and abs(a[0]-6+(a[1]-4)/4)<1.1:
        return
    i,j,w,h=plan.FARM
    if i<=a[0]<=b[0]<=i+w and j<=a[1]<=b[1]<=j+h:
        return
    side=r.choice((-1,1))
    if main or r.random()<.17:
        # Bent streetlights, snapped arms and dark lamps outnumber working fixtures.
        t=side*4.8
        k=r.uniform(-.63,.63)
        s=10
        d.block("concrete_dark",p(s,t,.38),(.51,.51,.84))
        d.beam("rust",p(s,t,.55),p(s+k,t,6.24),.16)
        d.beam("steel",p(s+k,t,6.15),p(s+k,side*2.75,6.78),.11)
        d.block("ink",p(s+k,side*2.75,6.72),(.5,.7,.18))
        if r.random()<.52:
            lamp=("warm","fault_amber","fault_warm","fault_cyan","warm")[(a[0]*3+a[1])%5]
            d.block(lamp,p(s+k,side*2.75,6.6),(.45,.66,.09))
        if main and r.random()<.32:
            d.block("dark",p(s,t,3.91),(.62,.64,1.56))
            d.block("fault_amber" if (a[0]+a[1])%3 else "amber_arc",p(s,t,4.3),(.71,.69,.31))
    if r.random()<(.28 if main else .077):
        _wreck(d,r,*p(length*.56,side*3.66,0)[:2],horizontal)
    if r.random()<.29:
        for _ in range(r.randint(2,6)):
            d.block(r.choice(("shale","concrete_dark","rust","sandstone")),
                    p(r.uniform(10,length-8),-side*r.uniform(4.6,5.9),.12),
                    (r.uniform(.4,1.4),r.uniform(.32,.7),r.uniform(.17,.57)),
                    rot=(r.uniform(-22,23),12,r.uniform(0,90)))


def _streets(d,cells,parcels,edges,stations):
    import ny_access
    import ny_courtyards
    import ny_housing
    import ny_lanes
    import ny_paving
    import ny_verges
    # Adjacent road plates extend six metres into the farm on all four sides.
    fx,fy,fw,fh=plan.FARM
    cells = {p for p in cells if not (fx<=p[0]<fx+fw and fy<=p[1]<fy+fh)}
    for j in sorted({j for i,j in cells}):
        row=sorted(i for i,k in cells if k==j)
        west=row[0]
        for i,nxt in zip(row,row[1:]+[1000]):
            if nxt==i+1:
                continue
            x0,x1=west*plan.DX,(i+1)*plan.DX
            y0=j*plan.DY
            d.block("tarmac",((x0+x1)/2,y0+plan.DY/2,-.51),(x1-x0+12,plan.DY,1.02))
            # Bridge the joints between long asphalt plates. Exact edge hits can
            # miss both adjacent triangles after FBX float conversion in Chaos.
            for joint in (y0,y0+plan.DY):
                d.strip("tarmac",(x0-6,joint,-.06),(x1+6,joint,-.06),1.5)
            west=nxt
    # The outermost streets extend six metres toward the dry valley. Individual
    # end caps avoid a duplicate surface along shared borough boundaries.
    for i,j in sorted(cells):
        for side in (-1,1):
            if (i,j+side) not in cells:
                x0=i*plan.DX-(6 if (i-1,j) not in cells else 0)
                x1=(i+1)*plan.DX+(6 if (i+1,j) not in cells else 0)
                y=(j+max(0,side))*plan.DY+side*3
                d.block("tarmac",((x0+x1)/2,y,-.51),(x1-x0,6,1.02))
    r=Random(536)
    # Keep all unchanged roads on their original random stream.
    retained=set(edges)
    discard=ny_access._Surveyor(d.s,d.group)
    for a,b in plan.roads(parcels):
        if (a,b) in retained and len(ny_lanes.line(a,b))==2:
            _furniture(d,r,a,b,stations)
        else:
            _furniture(discard,r,a,b,stations)
            if (a,b) in retained:
                ny_verges.furnish(d,a,b)
    houses=ny_housing.inventory()[0]
    for (i,j),(w,h,kind) in sorted(parcels.items()):
        if kind in ("plaza","farm"):
            continue
        if (i,j) in houses:
            ny_paving.build(d,(i,j))
            ny_verges.courts(d,(i,j),houses[i,j])
            ny_courtyards.build(d,(i,j),houses[i,j])
            continue
        x,y=plan.metres((i+w/2,j+h/2))
        d.block("floor" if kind!="park" else "gravel",(x,y,.046),
                (plan.DX*w-10,plan.DY*h-10,.12))
    for a,b in zip(plan.BROADWAY,plan.BROADWAY[1:]):
        x,y=plan.metres(a)
        u,v=plan.metres(b)
        d.strip("concrete_dark",(x,y,.049),(u,v,.049),10.42)
        for s in (-1,1):
            d.strip("old_paint",(x+s*4.36,y,.079),(u+s*4.36,v,.079),.27)
            # Granite planters picking out the triangular pedestrian plazas.
            for k in (1,2,3):
                f=(.75+.5*k)/4
                px,py=x+(u-x)*f+9*s,y+(v-y)*f+2*s
                d.block("concrete",(px,py,.5),(2.62,3.35,1.02),rot=(0,0,16.7))
                d.block("brush",(px,py,1.17),(2.11,2.95,.47),rot=(0,0,16.7))
                d.beam("bark",(px,py,1),(px+.53,py,6.1),.32)
                d.beam("bark",(px+.28,py,3.73),(px-1.34,py,5.52),.21)
                d.beam("bark",(px+.34,py,4.42),(px+2,py-1,5.37),.18)


def build(s,ground):
    import ny_transit
    cells,parcels,edges = plan.network()
    approach(s)
    stations = {(i,j) for line in ny_transit.STATIONS.values() for _,i,j in line}
    import ny_erosion
    ny_erosion.build(District(s,"NY_Erosion"),cells,parcels,edges,stations)
    if ground is not None:
        import ny_wind
        ny_wind.build(District(s,"NY_Dust"),edges)
        import ny_desert
        import ny_farm
        ny_desert.build(District(s,"NY_Desert"))
        ny_farm.build(District(s,"NY_Farm"),ground)
    _breakdown(District(s,"NY_Bridges"))
    _streets(District(s,"NY_Streets"),cells,parcels,edges,stations)
    for name,(a,b,style) in plan.BRIDGES.items():
        _span(District(s,"NY_Bridges"),name,a,b,style)
    for name,(a,b) in plan.TUNNELS.items():
        _tunnel(District(s,"NY_Bridges"),name.upper(),a,b)
    ny_transit.build(District(s,"NY_Transit"))
    buildings(s, cells, parcels)


def buildings(s, cells, parcels, district_type=District):
    import ny_blocks
    import ny_services
    for (i,j),(w,h,kind) in sorted(parcels.items()):
        if kind in ("plaza","farm"):
            continue
        district = cells[i,j]
        d = district_type(s,"NY_"+district)
        d.open_stairs = district_type is District
        d.lot = (i,j)
        r = Random(7761+453*i+j)
        module = ny_blocks if kind in ("block","tenement","wtc","empire","chrysler","flatiron","times") else ny_services
        module.build(d,r,district,*plan.metres((i+w/2,j+h/2)),plan.DX*w-14,plan.DY*h-14,kind)


def _tunnel(d,caption,a,b):
    # A drained river exposes the tunnel crown. Walking ramps descend from each
    # bank to an enclosed service bore just above the dry bed.
    x,y = plan.metres(a)
    u,_ = plan.metres(b)
    for l,r,z,t in zip((x+6,x+33,u-33),(x+33,u-33,u-6),(0,-6.7,-6.7),(-6.7,-6.7,0)):
        d.strip("tarmac",(l,y,z),(r,y,t),8)
        d.beam("concrete_dark",(l,y,z-.46),(r,y,t-.46),8,.85)
        for side in (-1,1):
            v=y+side*4
            d.beam("concrete",(l,v,z+1.9),(r,v,t+1.9),.55,4.34)
            d.beam("rust",(l,v,z+1),(r,v,t+1),.68,.26)
            d.strip("old_paint",(l,y+side*2.93,z+.03),(r,y+side*2.93,t+.03),.21)
    d.block("concrete_dark",((x+u)/2,y,-2.45),(u-x-66,8.72,.68))
    for n,s in enumerate(range(x+34,u-33,9)):
        for side in (-1,1):
            d.block("steel",(s,y+side*3.61,-4.72),(.35,.34,4.1))
            lamp = plan.tunnel_lamp(n) if side==(1 if n%2 else -1) else ("ink" if n%3==1 else "warm")
            d.block(lamp,(s,y+side*3.35,-3.62),(.74,.34,.14))
    for pos,k,face in ((x+33,-1,"left"),(u-33,1,"right")):
        d.block("ink",(pos,y,-2.67),(.8,9,1.6))
        d.sign("enamel",caption,(pos+k*.43,y,-2.67),.48,face)
        for side in (-1,1):
            d.block("signal",(pos+k*.46,y+side*3.54,-2.73),(.19,.32,.36))


def _rubble(d,r,x,y,scale=1):
    """Sediment piles with rebar and shattered concrete, kept off the centre line."""
    verts = [(x+.4*scale,y+.12,.29*scale)]
    for k in range(8):
        a = k*tau/8
        radius = scale*r.uniform(.65,1.24)
        verts.append((x+radius*cos(a),y+radius*sin(a),.008))
    d.surface("gravel",verts,[(0,1+k,1+(k+1)%8) for k in range(8)])
    for k in range(5):
        px,py=x+r.uniform(-.69,.69)*scale,y+r.uniform(-.69,.69)*scale
        d.block(r.choice(("sandstone","concrete_dark","shale","rust")),
                (px,py,.14*scale),(.83*scale,.41*scale,.32*scale),
                rot=(r.uniform(-20,25),r.uniform(-23,27),r.uniform(-88,88)))
    for k in range(3):
        t=r.uniform(-.64,.64)
        d.beam("rust",(x+t,y,.12),(x+t+r.uniform(-.28,.21),y+.3,r.uniform(.55,1.13)),.045)


def _breakdown(d):
    """Evacuation traffic frozen on the outer lanes. Both walking lanes stay open."""
    r=Random(345)
    for x,y in ((452,116.7),(446,116.5),(408,123.1),(386,116.8),
                (379,117.2),(368,123.1),(359,123.6)):
        _wreck(d,r,x,y,True)
        _rubble(d,r,x-2.7,y)
    for x in (358,386,421,432,443,450,460):
        _rubble(d,r,x,120+r.choice((-4.19,4.19)),r.uniform(1.1,1.78))
    # Gate booms, stripped wires and a faded evacuation-board on the bridge.
    for x,t in ((402,-1),(414,1)):
        y=120+4.63*t
        d.block("concrete_dark",(x,y,.54),(1.23,1.2,1.16))
        d.beam("rust",(x,y,.94),(x+.8,y,6.45),.22)
        d.block("ink",(x+.53,y,4.36),(.28,3.62,2.43),rot=(0,4,0))
        d.block("old_paint",(x+.76,y,5.41),(.19,3.62,.16))
        d.sign("paper","EVAC  04",(x+.79,y,4.72),.47,"right")
        d.sign("old_paint","WALK ONLY",(x+.79,y,3.83),.32,"right")
    for x,t in ((430,-1),(362,1),(393,-1),(470,1)):
        y=120+t*5.7
        for u,h in ((x,6.2),(x+15.3,12.2)):
            d.beam("rust",(u,y,0),(u,y-t*.18,h),.15)
        for i in range(9):
            def end(k):
                f=k/9
                return x+k*1.7,y-t*(.18+1.13*sin(f*3.14)),6.2+f*6-6.1*sin(f*3.14)
            d.beam("rubber",end(i),end(i+1),.062)
    for x,y in ((668.5,-578),(675.7,-572),(668.8,-568),(668.7,-543)):
        _wreck(d,r,x,y,False)
        _rubble(d,r,x,y-2.13,1.26)
