"""Capture actual opening planes while the source geometry is being built.

Windows.bin is packaged as UFS. Each record is centre, full width and full
height (three float32 vectors in UE cm), kind, horizontal and vertical pane
counts, finish. One area record can describe a whole bank of identical lights.
"""
from collections import Counter
from math import isfinite
from pathlib import Path
from struct import Struct
from tempfile import TemporaryDirectory

import ny_plan
from station_geometry import add, sub, mul, dot, unit, Station

RECORD = Struct("<9f4B")
OUTPUT = Path(__file__).resolve().parents[3]/"Content/0_/Glazing/Windows.bin"
WAREHOUSE = ("Shell","Roof","PeopleDoor","DispatchWindows","SeedRoomEnvelope",
             "SeedRoomDoor","SeedServiceDoor")


class Schedule:
    def __init__(self):
        self.rows = bytearray()
        self.count = Counter()
        self.seen = set()

    def emit(self,center,u,v,kind,n=1,m=1,style=0):
        data = (*center,*u,*v)
        assert all(map(isfinite,data)) and 0<n<=255 and 0<m<=255
        assert min(dot(u,u),dot(v,v))>1, data
        assert abs(dot(unit(u),unit(v)))<.002, data
        key = (kind,*(round(x,1) for x in data))
        if key in self.seen:
            return
        self.seen.add(key)
        self.rows.extend(RECORD.pack(*data,kind,n,m,style%256))
        self.count[kind]+=n*m

    def write(self):
        OUTPUT.parent.mkdir(parents=True,exist_ok=True)
        with TemporaryDirectory(dir=OUTPUT.parent) as temp:
            stream=Path(temp)/OUTPUT.name
            stream.write_bytes(b"AFGL"+len(self.seen).to_bytes(4,"little")+self.rows)
            stream.replace(OUTPUT)
        print("GLAZING",len(self.seen),dict(self.count),flush=True)


def _point(d,p):
    x,y,z = ny_plan.world(*d.point(p))
    return y,x,z


def _plane(d,corners,kind,n,m,style):
    table = getattr(d.s,"glazing",None)
    if table is None:
        return
    a,b,c,e = [_point(d,p) for p in corners]
    u = mul(add(sub(b,a),sub(c,e)),.5)
    v = mul(add(sub(e,a),sub(c,b)),.5)
    # Remove sub-millimetre rounding from the orthogonal frame.
    v = sub(v,mul(u,dot(u,v)/dot(u,u)))
    table.emit(mul(add(add(a,c),add(b,e)),.25),u,v,kind,n,m,style)


def window(d,corners,columns=1,rows=1,style=0):
    _plane(d,corners,0,columns,rows,style)


def triangle(d,corners,style=0):
    a,b,c=corners
    _plane(d,(a,b,add(c,mul(sub(b,a),.5)),add(c,mul(sub(a,b),.5))),1,1,1,style)


def upper(d,a,b,rows,pitch,bays,piers,damage):
    # Read the original elevation without altering the random stream or the
    # baked mesh order. Skip missing storeys and bays with a blast hole.
    from random import Random
    from ny_architecture import _Elevation
    e=_Elevation(a,b)
    spans=bays if piers else 1
    for floor,z in rows:
        wear=Random(round(z*138+a[0]*19+a[1]*313))
        lo,hi=z+pitch*.206,z+pitch*.794
        for i in range(spans):
            style=wear.randrange(8)
            if (floor,i)==damage:
                continue
            l=(i+.14)*e.w/spans-.01 if i else .065*e.w
            r=(i+.86)*e.w/spans+.01 if i+1<spans else .935*e.w
            n=max(1,round((r-l)/1.38))
            m=2 if hi-lo>1.62 and (pitch<3.55 or style in (1,4,6)) else 1
            window(d,e.rect(l,r,lo,hi,.147),n,m,32|style)


def shop(d,x,y,w,h,kind,blown):
    a=w/2
    front=y-h/2
    gap=2.08 if kind=="times" else 1.31
    sill=1.04 if kind=="house" else .87
    for s in (-1,1):
        l,r=sorted((s*(gap+.28),s*(a-min(a*.3,2.45))))
        if r-l>.2:
            n=max(1,round((r-l)/1.48))
            # Retain the missing centre of the blast-damaged shopfront.
            if s!=blown:
                window(d,[(x+u,front+.1,z) for u,z in
                       ((l,sill+.06),(r,sill+.06),(r,2.64),(l,2.64))],n,1,132)
            else:
                window(d,[(x+u,front+.1,z) for u,z in
                       ((l,2.22),(r,2.22),(r,2.64),(l,2.64))],n,1,1)
        for t in (-1,1):
            cy=y+t*h*.1945
            extent=.0835*h+.24
            window(d,[(x+s*(a-.12),cy+s*u,z) for u,z in
                      ((-extent,1.24),(extent,1.24),(extent,2.54),(-extent,2.54))],
                   max(1,round(extent*2/1.27)),1,131)
        l,r=sorted((s*.06,s*(a-.24)))
        window(d,[(x+u,y+h/2-.12,z) for u,z in
                  ((r,1.76),(l,1.76),(l,2.65),(r,2.65))],max(1,round((r-l)/1.34)),1,2)


def warehouse(table):
    # Record only the station's architectural lights. Coordinates stay local
    # to the named component so that the three moving doors carry their glass.
    import exterior
    class Measure(Station):
        def box(self,group,mat,center,size,*args,**kwargs):
            if mat!="glass":
                return
            x,y,z=sub(center,self.pivots.get(group,(0,0,0)))
            w,h,t=size
            axis=(w,0,0) if w>h else (0,-h,0)
            heights=[z-t/2,z+t/2]
            # The horizontal rails sit below the midline of both groups.
            if group in ("Shell","Roof"):
                heights.insert(1,344 if group=="Shell" else 555)
            for low,top in zip(heights,heights[1:]):
                table.emit((x,-y,(low+top)/2),axis,(0,0,top-low),
                           16+WAREHOUSE.index(group),3 if group=="Shell" else 1)
    exterior.build(Measure())


def basin(table):
    import sys
    sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"Caldera"))
    try:
        import sanctum
        hall=sanctum.build()
        for x,y,z,w,h in hall.lights:
            e,n,t=ny_plan.basin_world(x,y,z)
            table.emit((n,e,t),(0,w,0),(0,0,h),4,1,2,6)
        import ny_basin_glazing
        ny_basin_glazing.add_windows(table)
    finally:
        sys.path.pop(0)


def finish(scene):
    warehouse(scene.glazing)
    basin(scene.glazing)
    scene.glazing.write()


if __name__=="__main__":
    # Regenerate just the instance stream when no static part changed.
    # Importing by name also makes this module available to the parcel hooks.
    import ny_architecture

    class Measure(Station):
        def prism(self,*args,**kwargs):
            pass

    scene=Measure()
    scene.glazing=Schedule()
    ny_architecture.build(scene)
    finish(scene)
