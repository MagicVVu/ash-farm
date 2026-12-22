"""Replay the four Manhattan shells, including their original blast footprints.

The survey receives only architectural openings from the solid mesh builders.
It sends real panes to the shared schedule without writing any extra static
geometry to the visual tiles. All points are expressed in local city metres.
"""
from math import dist

from ny_access import _Surveyor
from ny_glazing import triangle, window
import ny_landmarks
from station_geometry import add, cross, mul, sub, unit


def _light(d,p,l,r,lo,hi,out,columns,rows,style):
    window(d,[p(u,z,out) for u,z in ((l,lo),(r,lo),(r,hi),(l,hi))],
           columns,rows,style)


class _Shell(_Surveyor):
    def __init__(self,d,kind,x,y):
        # Do not re-register the entrances in the district survey.
        super().__init__(None,"")
        self.d,self.kind,self.x,self.y=d,kind,x,y

    def lobby_light(self,p,l,r,boarded):
        # Steel chips hang at the top. The complete lower rail and the holes
        # with bent reinforcing bars are retained on the original mesh.
        _light(self.d,p,l+.293,r-.293,2.98 if boarded else 1.12,4.08,-.114,
               2,1 if boarded else 2,3 if boarded else 4)

    def tower_bay(self,p,side,j,count,l,r,z,pitch,roof,mat):
        def jamb(i):
            return .192 if i%3==0 or i==count else .117
        l,r=l+jamb(j),r-jamb(j+1)
        low=z+pitch*.24+.026
        high=min(z+pitch-.073,roof-.493)
        flat=self.kind=="flatiron"
        if flat:
            # Stay below the projecting terracotta cornice on each tier.
            high=min(high,roof-1.03)
        # Exclude blank elevations behind the crown frieze and the projecting
        # Fifth Avenue and Lexington Avenue door surrounds.
        if self.kind=="chrysler" and z>38 and roof==41:
            return
        if side==0 and not flat:
            threshold=4.35 if self.kind=="chrysler" else 4.1
            if high<=(11.9 if self.kind=="chrysler" else 10.35):
                x0,x1=p(l,z)[0]-self.x,p(r,z)[0]-self.x
                if x0<threshold and x1>-threshold:
                    if x0<-threshold:
                        r=l-threshold-x0
                    elif x1>threshold:
                        l=r+threshold-x1
                    else:
                        return
        if flat and side<8 and z<9.1 and abs(p((l+r)/2,z)[0]-self.x)<1.63:
            # The masonry oculus has its own radial lights. Preserve the
            # narrow transoms above it and the outermost pair of verticals.
            low=max(low,9.065)
        if r-l<.17 or high-low<.3:
            return
        if self.kind=="empire" and side in (0,2) and 45<=z<111:
            # The paired limestone fins stand in front of these two strips.
            mid=abs(p((l+r)/2,z)[0]-self.x)
            if 3.92<mid<5.08:
                return
        style={"fault_warm":5,"soot":1,"dark":2,"steel":3}[mat]
        _light(self.d,p,l,r,low,high,.098,2 if flat and side>=8 else 1,2,style)

    def crown_light(self,p,a,b,k,i):
        # Each arc is elliptical. Trim the longer side along its own ray so
        # the actual triangular pane fits both ribs without crossing either.
        right=p(a+.025,.917,.063)
        left=p(b-.025,.917,.063)
        tip=p((a+b)*.5,.55,.063)
        extent=min(dist(tip,right),dist(tip,left))
        ends=[add(tip,mul(unit(sub(v,tip)),extent)) for v in (right,left)]
        triangle(self.d,[*ends,tip],5 if k==0 and i==6 else 2)

    def curtain_row(self,at,inverted,f,n,missing):
        """Fit the horizontal glass lights inside the narrowing WTC facets."""
        # The left and right edges converge linearly. Each strip is as wide
        # as its narrow end, and oriented along the actual 3-D facade normal.
        u=unit(sub(at(1,0),at(0,0)))
        rise=sub(at(.5,1),at(.5,0))
        normal=unit(cross(u,mul(rise,-1 if inverted else 1)))
        depth=mul(normal,.058)
        def point(x,t):
            return add(add(at(.5,t),mul(u,x)),depth)
        a,b=(f+.037)/56,(f+.963)/56
        if f==55:
            half=dist(at(0,a),at(1,a))*.49
            edge=(half,-half) if inverted else (-half,half)
            triangle(self.d,[point(edge[0],a),point(edge[1],a),point(0,b)],3)
            return
        width=dist(at(0,b),at(1,b))
        # Skip exactly the bays missing on the solid shell. A run of intact
        # lights is encoded as one instanced bank, even on the oblique faces.
        start=0
        for stop in [*missing,n]:
            if stop>start:
                l=width*(start/n-.5)
                r=width*(stop/n-.5)
                lo,hi=(b,a) if inverted else (a,b)
                window(self.d,[point(l,lo),point(r,lo),point(r,hi),point(l,hi)],
                       columns=stop-start,style=3 if inverted else 4)
            start=stop+1


def build(d,kind,x,y):
    if kind!="times":
        ny_landmarks.build(_Shell(d,kind,x,y),None,None,x,y,None,None,kind)
