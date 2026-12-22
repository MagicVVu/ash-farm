"""Breakable lights outside the main Caldera nave. Dimensions in basin cm.

The relay roof uses the glass section already present in each house. The
remaining lights sit in the existing ironwork, outside the playable aisles.
"""
from math import cos, pi, sin, tau
from pathlib import Path
import sys

import ny_plan


def _emit(table, center, across, up, columns, rows, kind=4):
    # FBX imports reverse north. The basin meshes then yaw 90 degrees in UE.
    e,n,z=ny_plan.basin_world(*center)
    table.emit((n,e,z),(across[1],across[0],across[2]),(up[1],up[0],up[2]),
               kind,columns,rows)


def _relays(table):
    # build_relays.chapel: only strips 1 and 6 are glass. EclipseBasin::Rooms
    # supplies each pivot, including the 5 cm higher western threshold.
    for e,z in ((-1280,5),(1280,0)):
        for side in (-1,1):
            for index in (1,6):
                center=(e+side*196,1870-300+86*index,z+519.5)
                _emit(table,center,(0,side*85,0),(-392*side,0,181),1,3,kind=5)


def _service_bays(table,territories):
    # The valve house faces south. Building.world mirrors both horizontal
    # axes there. Four lights fit between the five brass stops in each bay.
    for i in range(len(territories.SITES)):
        building=territories.Building(None,i)
        for side in (-1,1):
            for y in (-188,188):
                # Sit in front of the crossed bracing, under the metal hood.
                center=building.world(541*side,y,289)
                _emit(table,center,(0,side*building.side*208,0),(0,0,262),4,3)


def _rim(table,rim):
    # The spring lines are sampled from the graded terrain, not the rounded
    # centre heights on the plan. Reuse the exact plot transforms in masonry.
    city=rim.build()
    for (fn,xy,angle,args),plot in zip(city.plots,city.plan["features"]):
        p=rim.Block(city,"Rim"+plot["sector"],xy,angle)
        if fn=="end_tower":
            # End towers have eight slit windows. The two at the pipe entry
            # retain only their top light above the flanges, never behind them.
            sign=rim.ARCS[plot["sector"]][-1]
            for i in range(8):
                a=(i+.5)*tau/8
                u,v=cos(a),sin(a)
                e,n=p.xy(3.405*u,3.405*v)
                feed=u*sign>.9
                bottom,top=(13.08 if feed else 10.965),13.295
                center=(100*e,100*n,100*(args[0]+(bottom+top)*.5))
                across=(-114*(p.c*v+p.s*u),114*(p.c*u-p.s*v),0)
                _emit(table,center,across,(0,0,100*(top-bottom)),1,1 if feed else 2)
        elif fn=="tenement" and plot["bay"] in (2,6):
            # masonry._street_house: only the first and last houses retain a
            # fanlight. Keep both sectors beside every snapped ray empty.
            missing=(3,) if plot["bay"]==2 else (6,7)
            e,n=p.xy(0,-3.19)
            spring=100*(p.high(4,4)+2.8)
            for j in range(9):
                if j in missing or j+1 in missing:
                    continue
                a=(j+.5)*pi/9
                half=pi/18-.011
                w=2*296*sin(half)
                r=296*cos(half)
                u,v=cos(a),sin(a)
                center=(100*e+p.c*r*u*.5,100*n+p.s*r*u*.5,spring+r*v*.5)
                _emit(table,center,(-p.c*w*v,-p.s*w*v,w*u),
                      (-p.c*r*u,-p.s*r*u,-r*v),1,1,kind=1)


def _furnace(table,courts):
    # build_citadels.furnace: narrow banks between the surviving pairs of
    # ceramic ribs. Preserve the gaps at the broken decks and tapered crown.
    e,n=courts.SITES[1][:2]
    def tip(i):
        a=tau*(i+.5)/12
        return 10350+1020*sin(9*a)+510*cos(3*a)
    for j in range(12):
        a=j*tau/12
        u,v=cos(a),sin(a)
        ceiling=min(tip(j-1),tip(j))
        for k in range(7):
            z=4560+k*807
            if z+574>ceiling:
                break
            deck=0 if z<5510 else 1 if z<8040 else 2
            if (j+deck)%7==1 or (deck==2 and j in (7,8,9)):
                continue
            bottom=max(4430,z-177)
            top=min(z+177,(5510,8040,9680)[deck]-100)
            _emit(table,(e+910*u,n+910*v,(bottom+top)*.5),
                  (-284*v,284*u,0),(0,0,top-bottom),2,2)


def add_windows(table):
    # Caldera's authoring modules also add Fauna to the import search path.
    # Keep the caller's path intact when exporting from Blender or Python.
    previous=sys.path[:]
    sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"Caldera"))
    try:
        import courts
        import rim
        import territories
        _relays(table)
        _service_bays(table,territories)
        _rim(table,rim)
        _furnace(table,courts)
    finally:
        sys.path[:]=previous
