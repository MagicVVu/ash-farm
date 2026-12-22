"""Lift stops for intact offices, Manhattan landmarks and public upper rooms.

All source dimensions below are in the building generator's metres. Stops
are in UE world cm with depth along +X (from the street into the lobby).
The first stop is a clear call point off the entrance aisle. On upper floors
the stop is the centre of a rectangle clear of the original facade geometry.
"""
from collections import Counter
from math import pi, sin
from random import Random

import ny_access
import ny_blocks
import ny_plan
from station_geometry import Station


class _Plan:
    def __init__(self, name, kind, style, x, y, scale=1., sidewalk=0.):
        self.data = dict(name=name, kind=kind, style=style, yaw=0., stops=[])
        self.x, self.y, self.s, self.z = x, y, scale, sidewalk

    def add(self, x, y, bottom, top, width, depth):
        east,north,base = ny_plan.world(self.x+x*self.s, self.y+y*self.s, self.z+bottom*self.s)
        stops = self.data["stops"]
        level = len(stops)+1
        height = (top-bottom)*self.s*100
        assert height >= 210 and min(width,depth)*self.s >= 4, (self.data["name"],level,height)
        assert not stops or stops[-1][3]+stops[-1][6] <= base+.01
        stops.append((level,north,east,base,100*depth*self.s,100*width*self.s,height))

    def room(self, left, right, front, back, bottom, top):
        self.add((left+right)/2, (front+back)/2, bottom, top, right-left, back-front)

    def stack(self, x, y, width, depth, base, top, rows):
        # A physical setback can have 48 cm of overhanging stone courses.
        # In compressed facades reduce the number of rooms only where the
        # nominal window pitch cannot accommodate a capsule plus a floor.
        count = min(rows, int((top-base+.12)/2.221))
        assert count, (self.data["name"],base,top)
        pitch = (top-base+.12)/count
        for i in range(count):
            lo = base+i*pitch
            self.add(x,y,lo,lo+pitch-.12,width,depth)


class _Office(ny_access._Surveyor):
    """Replay the real RNG: the setback and collapse depend on window damage."""
    def office(self, district, x, y, w, h, base, u, v, a, b, z, floors, collapse):
        self.tower = (u,v,a,b,z,floors,collapse)
        self.base = base
        self.cap = False
        self.scars = []
        self.plan = _Plan(district+" Office",2,10,x,y)
        self.plan.add(2.55, -h/2+1.85, .14, 2.95, w, h)
        self.podium = (w,h)

    def surface(self, material, verts, faces):
        # A few soot strips from the damaged upper tower project down into
        # the wider podium. Keep each podium room on the inside of the strip.
        if hasattr(self,"tower") and min(p[2] for p in verts)<self.base:
            xs,ys,zs = zip(*verts)
            self.scars.append((min(xs)-self.plan.x,max(xs)-self.plan.x,
                               min(ys)-self.plan.y,max(ys)-self.plan.y,min(zs)))

    def block(self, material, center, size, *args, **kwargs):
        if hasattr(self,"tower"):
            u,v,a,b,z,_,broken = self.tower
            if not broken and center==(u,v,z+4) and size==(.78*a,.78*b,8):
                self.cap = True

    def result(self):
        u,v,a,b,z,floors,broken = self.tower
        x,y = u-self.plan.x,v-self.plan.y
        # First row of podium windows is above the existing 3.18 m ceiling.
        w,h = self.podium
        n = round((self.base-3.6)/3.6)
        pitch = (self.base-3.6-.24)/n
        for i in range(n):
            low = 3.6+pitch*i
            high = low+pitch-.12
            l,r,f,t = -w/2+.26,w/2-.26,-h/2+.26,h/2-.26
            for x0,x1,y0,y1,z0 in self.scars:
                if z0>high+.05:
                    continue
                if x1-x0<.01:
                    if x0>x:
                        r = min(r,x0-.12)
                    else:
                        l = max(l,x1+.12)
                elif y1-y0<.01:
                    if y0>y:
                        t = min(t,y0-.12)
                    else:
                        f = max(f,y1+.12)
            self.plan.room(l,r,f,t,low,high)
        # Keep the top of the tower below the hanging wreckage. Incomplete
        # slabs and exposed cores never become usable storeys.
        top = z-(.48 if self.cap else .39 if broken else .13)
        self.plan.stack(x,y,a-.5,b-.5,self.base+.36,top,floors)
        if self.cap:
            self.plan.stack(x,y,.78*a-.5,.78*b-.5,z+.49,z+7.9,2)
        return self.plan.data


_TIERS = {
    # End height, width, depth and facade rows from ny_landmarks._tiers.
    "empire": ((14,30,19,4),(23,27,17.8,4),(32,24,16,4),(45,21,14,6),
               (111,18.5,12.6,31),(119,15,11,4),(126,12,9.8,3),
               (130,10,9,2),(134,8.3,7.4,2)),
    "chrysler": ((19,29,19,6),(29,24.5,17.9,5),(41,20,16.5,5),
                 (92,15.6,14.6,24),(99,14.8,14,3),(104,13.6,13.6,2)),
}


def _landmark(kind, x, y, w, h):
    if kind in _TIERS:
        p = _Plan("Empire State" if kind=="empire" else "Chrysler",3,10,x,y)
        p.add(1.86 if kind=="empire" else 2.5,-7.25,.128,3.05,_TIERS[kind][0][1],19)
        low = 5
        for high,width,depth,rows in _TIERS[kind]:
            # The first stainless arch has a solid bottom at 101.995 m.
            # Runoff on some narrower setbacks hangs 75 cm below the sill.
            top = high-.8
            if kind=="chrysler":
                top = min(top,101.95)
                if high==99:  # The corner eagles extend through the facade.
                    depth -= 2
            elif high==134:   # Diagonal mast stays at the final setback.
                top = 132.56
            p.stack(0,0,width-.58,depth-.58,low+.1,top,rows)
            low = high
    elif kind=="wtc":
        p = _Plan("One World Trade",3,10,x,y)
        p.add(2.5,-7.35,.128,3.05,19.3,19.3)
        p.stack(0,0,18.8,18.8,5.2,17.92,4)
        # The eight facets are bounded by |x|,|y|<=9.65 and
        # |x|+|y|<=9.65*(2-t). Use the section at the top of each room.
        for i in range(52):
            a = 9.65*(2-(i+1)/52)-(.94 if 34<=i<=37 else .6)
            p.add(0,0,18.08+i*117.93/52,17.96+(i+1)*117.93/52,a,a)
    elif kind=="flatiron":
        p = _Plan("Flatiron",3,16,x,y)
        p.add(-1.94,-4.82,.128,3.05,23.36,20.09)
        # The largest axis-aligned rectangle sits against the broad rear.
        tip = 2.43*sin(pi/3)
        slope = (11.68-tip)/(10.82+8.055)
        start = (10.82-8.055-tip/slope)/2
        width = 2*(tip+(start+8.055)*slope)-.62
        for lo,hi,rows in ((5,12,3),(12,39,12),(39,44,2),(44,49,2)):
            p.stack(0,(start+10.52)/2,width,10.52-start,lo+.15,hi-.54,rows)
    else:
        # Times Square has one tall newsroom and fifteen rows under the
        # snapped lift shaft. Both its plan and front are inset from the lot.
        assert kind=="times"
        p = _Plan("Times Square",3,6,x,y+.055*h)
        p.add(-2.5,-.33*h+2.05,.14,3.3,.64*w,.66*h)
        p.stack(0,0,.64*w-.64,.66*h-.64,4.99,57.8,15)
    return p.data


_PUBLIC = {"hospital": ("Hospital",11,5), "school": ("School",12,3),
           "police": ("Police",13,4), "shelter": ("Relief Post",6,2)}


def _civic(kind, x, y, w, h):
    def plan(name, style):
        # Same authored lot scale and sidewalk offset as ny_services._Lot.at.
        width,depth = (180,108) if kind=="airport" else (36,28)
        return _Plan(name,4,style,x,y,min(w/width,h/depth),.106)

    if kind in _PUBLIC:
        name,style,count = _PUBLIC[kind]
        p = plan(name,style)
        p.add(2.55,-4.8,.04,2.94,27.6,19)
        # Stay inside the mullions, behind the hospital lift shaft and
        # school belfry. The 30 cm concrete slabs at each level stay intact.
        front = {"hospital":-3.85,"school":-2.77}.get(kind,-5.92)
        for i in range(1,count):
            p.room(-12.67,12.67,front,10.85,3.8*i+.1,3.8*i+3.51)
    elif kind in ("station","cityhall"):
        p = plan("Station" if kind=="station" else "City Hall",14 if kind=="station" else 16)
        p.add(3.65,-3.8,.04,3.1,30,17)
        p.room(-14.72,14.72,-4.82,11.52,5.86,10.12)
    elif kind=="fire":
        p = plan("Fire Station",15)
        p.add(4.55,-4.64,.04,3.2,27,19)
        p.room(-8.3,13.19,-6.72,11.72,6.6,10.58)
        # Third storey exists only in the hose-drying tower.
        p.room(-14.3,-8.9,-7.6,6.8,13.93,18.27)
    elif kind=="theatre":
        p = plan("Theatre",14)
        p.add(2.74,-5.89,.04,3.08,27,18.8)
        p.stack(0,5.88,20.5,10.13,5.86,13.87,2)
    elif kind=="airport":
        code = "JFK" if y<400 else "LGA"
        p = plan(code+" Terminal",14)
        p.add(3.65,40.18,.04,3.1,104,27)
        p.room(-58.1,44.1,16.55,41.85,4.88,9.13)
        yield p.data
        p = plan(code+" Control",15)
        p.add(62.04,25.15,.04,3.1,7.36,7.36)
        # The concrete stem has no rooms. The dodecagonal cab starts at 30 m.
        p.add(60,27,30.1,33.92,9.35,9.35)
    else:
        return
    yield p.data


def _parcels():
    cells,parcels = ny_plan.lots()
    for (i,j),(cols,rows,kind) in sorted(parcels.items()):
        district = cells[i,j]
        x,y = ny_plan.metres((i+cols/2,j+rows/2))
        w,h = ny_plan.DX*cols-14,ny_plan.DY*rows-14
        args = district,x,y,w,h,kind
        if kind=="block" and district in ("Downtown","Midtown"):
            d = _Office(Station(),"NY_"+district)
            d.lot = (i,j)
            ny_blocks.build(d,Random(7761+453*i+j),*args)
            plans = [d.result()]
        elif kind in ("empire","chrysler","flatiron","wtc","times"):
            plans = [_landmark(kind,x,y,w,h)]
        else:
            plans = list(_civic(kind,x,y,w,h))
        if plans:
            yield (i,j),args,plans


def buildings():
    for _,_,plans in _parcels():
        yield from plans


def _intersects(points, low, high):
    """Clip the source polygon to the clear volume, including sloping skins."""
    for axis in range(3):
        for limit,sign in ((low[axis],1),(high[axis],-1)):
            clipped = []
            previous = points[-1]
            a = sign*(previous[axis]-limit)
            for current in points:
                b = sign*(current[axis]-limit)
                if (a<0)!=(b<0):
                    clipped.append(tuple(p+(q-p)*a/(a-b) for p,q in zip(previous,current)))
                if b>=0:
                    clipped.append(current)
                previous,a = current,b
            if not clipped:
                return False
            points = clipped
    return True


class _Clearance(Station):
    """NY borough collision uses the faces of the mesh, not solid volumes."""
    def __init__(self, plans, doors):
        super().__init__()
        self.boxes = []
        for plan in plans:
            name = plan["name"]
            # In Blender source axis order east is X, north is Y.
            for level,north,east,z,depth,width,height in plan["stops"]:
                if level==1:
                    # Existing paint lines rise up to 1.4 cm above the floor.
                    width,depth,height = 190,180,210
                bottom = z+(1.5 if level==1 else .5)
                self.boxes.append(((name,level),(east-width/2,north-depth/2,bottom),
                                   (east+width/2,north+depth/2,z+height)))
            _,north,east,z,*_ = plan["stops"][0]
            x,y,_ = min(doors,key=lambda p:(p[0]-east)**2+(p[1]-north)**2)
            # Sweep a box enclosing the player capsule (r42, height 192)
            # from the threshold straight in, then across the lobby. Allow
            # the shallow threshold tread and floor trims underfoot.
            for u,v in ((x,north),(east,north)):
                self.boxes.append(((name,"approach"),(min(x,u)-42,min(y,v)-42,z+6),
                                   (max(x,u)+42,max(y,v)+42,z+200)))
                x,y = u,v

    def prism(self, group, mat, verts, faces):
        x,y,z = zip(*verts)
        x0,y0,z0 = min(x),min(y),min(z)
        x1,y1,z1 = max(x),max(y),max(z)
        for label,low,high in self.boxes:
            if (x1<low[0] or x0>high[0] or y1<low[1] or y0>high[1]
                    or z1<low[2] or z0>high[2]):
                continue
            for face in faces:
                points = [verts[i] for i in face]
                if _intersects(points,low,high):
                    raise AssertionError((group,label,mat,points))


def verify():
    """Run independently with Python. No editor, asset writes or FBX needed."""
    import lost_city
    import ny_services

    counts = Counter()
    stops = []
    for (i,j),args,plans in _parcels():
        module = ny_services if plans[0]["kind"]==4 else ny_blocks
        def replay(d):
            d.lot = i,j
            module.build(d,Random(7761+453*i+j),*args)
        group = "NY_"+args[0]
        survey = Station()
        survey.doorways = []
        replay(ny_access._Surveyor(survey,group))
        doors = [ny_plan.world(*line[-2]) for _,_,_,line in survey.doorways]
        replay(lost_city.District(_Clearance(plans,doors),group))
        for plan in plans:
            counts[plan["kind"]] += 1
            stops.extend(plan["stops"])
    assert counts=={2:111,3:5,4:62}, counts
    assert len(set(stop[1:4] for stop in stops))==len(stops)
    print("Verified",sum(counts.values()),"buildings and",len(stops),"lift stops")
    print("Minimum headroom (cm)",round(min(s[6] for s in stops),2))
    print("Smallest dimension (cm)",round(min(min(s[4:6]) for s in stops),2))


if __name__=="__main__":
    verify()
