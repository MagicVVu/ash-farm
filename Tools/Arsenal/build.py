"""Blender background build for Greyline's first person kit, in centimetres.
The source is right handed: forward +X, left +Y, up +Z. FBX flips Y for UE.
"""
from pathlib import Path
from math import sin, cos, tau, radians
import argparse
import sys
import json

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / "ArtSource/Arsenal"
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parent/"M04/Warehouse"))
from build_station import Station, make_part, build_material, PALETTE, export_part, collection

s = Station()


def part(name):
    global group
    group = "FP_" + name


def box(mat, pos, size, bevel=.08, rot=(0, 0, 0)):
    s.box(group, mat, pos, size, bevel, rot)


def cyl(mat, start, end, radius, sides=18):
    s.cyl(group, mat, start, end, radius, sides)


def sweep(mat, rings, sides=16, axis=(0, 0, 1)):
    """Loft oval sections with parallel transport to follow curved fabric and joints."""
    points = [Vector(r[:3]) for r in rings]
    verts, faces = [], [tuple(reversed(range(sides)))]
    u = Vector(axis)
    for k, (p, section) in enumerate(zip(points, rings)):
        fwd = (points[min(k+1,len(points)-1)] - points[max(k-1,0)]).normalized()
        u = (u - fwd * u.dot(fwd)).normalized()
        v = fwd.cross(u)
        for i in range(sides):
            a = tau*i/sides
            verts.append(p + u*(cos(a)*section[3]) + v*(sin(a)*section[4]))
            if k:
                j = (k-1)*sides + i
                nxt = (k-1)*sides + (i+1)%sides
                faces.append((j,nxt,nxt+sides,j+sides))
    faces.append(tuple(range(len(verts)-sides, len(verts))))
    s.prism(group,mat,verts,faces)


def lathe(mat, profile, z, y=0, sides=36):
    """Turn a closed profile (X, radius), outer edge from breech to muzzle."""
    verts = [(x,y+r*cos(i*tau/sides),z+r*sin(i*tau/sides))
             for x,r in profile for i in range(sides)]
    faces = []
    for k in range(len(profile)):
        for i in range(sides):
            a = k*sides+i
            b = k*sides+(i+1)%sides
            faces.append((a,b,(b+sides)%len(verts),(a+sides)%len(verts)))
    s.prism(group,mat,verts,faces)


def ring(mat, x, length, z, outer, inner, y=0, bevel=.11, sides=36):
    a,b = x-length/2,x+length/2
    d = min(bevel,length*.32,(outer-inner)*.35)
    lathe(mat, [(a,outer-d),(a+d,outer),(b-d,outer),(b,outer-d),
                (b,inner+d),(b-d,inner),(a+d,inner),(a,inner+d)],z,y,sides)


def bolt(x, y, z, sign, r=.32):
    cyl("zinc",(x,y,z),(x,y+sign*.14,z),r,12)
    cyl("dark",(x,y+sign*.13,z),(x,y+sign*.17,z),r*.57,6)


def glove(left, pose):
    part(pose + ("L" if left else "R"))
    open_hand = pose in ("Open", "Rest")
    relaxed = pose == "Rest"
    side = 1 if left else -1
    # In a gripping pose the centre of the vertical grip is the pivot. In a
    # reaching pose the wrist itself is the pivot, for natural wrist rotation.
    wrist = Vector((0,0,0) if open_hand else (-6,3*side,-.5))
    direction = Vector((-1,(.54 if open_hand else .79 if left else .41)*side,
                        -.36 if open_hand else -.29 if left else -.46))
    def band(mat, sections):
        sweep(mat,[(*tuple(wrist+direction*t),a,b) for t,a,b in sections],24)

    # Blue-grey sleeve. Keep the original wrist centre and forearm silhouette.
    band("dark",[(3,3.8,3.5),(4,4.4,4),(5,4.65,4.35),(6,4.35,4),(7,4.95,4.8),
                  (9,5.25,4.9),(9.7,5.05,4.75),(10.8,5.6,5),(12,5.75,5.35),
                  (13,5.32,5.2),(14,5.8,5.65),(16,6.1,5.65),(18,6,5.5),
                  (21,6.4,6),(26,6,5.7),(32,5.7,5.55),(42,6.7,6.5),(58,7.4,7)])
    band("rubber",[(-1,3.22,3.35),(-.5,3.65,3.6),(.2,3.84,3.75),
                   (3.4,3.88,3.8),(3.8,4,4.02),(4.1,3.6,3.6)])
    band("enamel",[(.25,3.84,3.8),(.42,4,3.92),(.96,4,3.92),(1.07,3.85,3.79)])
    band("dark",[(1.24,3.85,3.8),(1.37,4,3.92),(2.65,4.07,4),(2.77,3.85,3.8)])
    band("orange",[(2.8,3.95,3.87),(3.25,3.99,3.91)])
    for t in (4.8,5.3,5.8):
        band("rubber",[(t,4.65,4.4),(t+.25,4.62,4.36)])

    def finger(path, width=1):
        # Deliberately flatten the distal pad. The joint constrictions separate
        # the phalanges even at a grazing angle under the sights.
        radii = [1,1.04,.92,.99,.86,.92,.8,.52,.19]
        # Insert recessed black flex joints between enamel segments in the same
        # closed loft. Nothing is added outside the finger or inside the grip.
        rings, joints = [], []
        for i, ((x,y,z),a) in enumerate(zip(path,radii)):
            if i in (2,4):
                p = Vector((x,y,z))
                for j in (i-1,i,i+1):
                    q = p.lerp(Vector(path[j]),.14)
                    r = width * (a*.94 if i==j else a+.14*(radii[j]-a))
                    rings.append((q.x,q.y*side,q.z,r,r*.94))
                joints.append(len(rings)-3)
            else:
                rings.append((x,y*side,z,a*width,a*width*.94))
        geo = s.groups[group]
        start = len(geo.indices)+1  # skip the base cap
        sweep("enamel",rings,14,(0,1,0) if open_hand else (0,0,1))
        for k in joints:
            geo.indices[start+14*k:start+14*(k+2)] = [geo.slots.index("rubber")]*28
    if open_hand:
        palm = s.groups[group]
        wrist_end = len(palm.vertices)
        sweep("rubber",[(-2,0,0,2.7,3.25),(0,0,0,2.8,3.3),(2,0,.4,2.55,3.8),
                        (5,0,.64,2.21,4.44),(8,0,.25,1.81,4.5),(10,0,-.25,1,3.85)],22)
        box("enamel",(4.8,0,2.53),(6.1,6.9,.75),.36,(0,5,0))
        box("dark",(4.4,0,2.97),(3.6,3.5,.32),.15,(0,5,0))
        for i in range(3):
            box("orange",(3.65+.65*i,0,3.23-.05*i),(.34,2.1-.35*i,.17),.04,(0,5,18))
        for i,length in enumerate((8.8,9.45,8.66,6.8)):
            y = -3.1+i*2.08
            w = (1,.99,.96,.85)[i]
            box("enamel",(7.7,y*side,1.96),(2.65,1.84,.93),.4,(0,18,0))
            if relaxed:
                # The index rests on the trigger. The shorter fingers curl
                # progressively farther around the imaginary controller.
                angle = (28,39,44,50)[i]
                x,z = 8.45,.16
                path = [(x,y,z)]
                for fraction, pitch in ((.23,angle),(.16,angle+9),(.13,angle+48),
                                        (.15,angle+58),(.12,angle+91),(.1,angle+99),
                                        (.07,angle+102),(.04,angle+105)):
                    x += length*fraction*cos(radians(pitch))
                    z -= length*fraction*sin(radians(pitch))
                    path.append((x,y,z))
                finger(path,w)
                box("enamel",(path[1][0]+.64,y*side,path[1][2]+.76),
                    (1.86,1.53*w,.73),.3,(0,angle+5,0))
            else:
                finger([(8.5+length*t, y*(1+.58*t),.35-1.42*t-1.77*t*t-(i*.11)*t)
                        for t in (0,.24,.37,.45,.65,.76,.9,.97,1)],w)
                box("enamel",(10.47,y*side*1.14,.85),(1.85,1.49,.73),.32,(0,18,side*y*3))
        if relaxed:
            finger([(1,-1.7,-.5),(2,-3.3,-.56),(3.6,-4.64,-.94),(5,-5.1,-1.7),
                    (6,-5.2,-2.53),(6.9,-5.04,-3.78),(7.33,-4.7,-4.48),
                    (7.42,-4.55,-4.83),(7.48,-4.44,-5.02)],1.4)
            # Turn the palm inward, keeping the wrist pivot and cuff fixed.
            a = radians(-64*side)
            palm.vertices[wrist_end:] = [(x,y*cos(a)-z*sin(a),y*sin(a)+z*cos(a))
                                         for x,y,z in palm.vertices[wrist_end:]]
        else:
            finger([(1,-1.7,-.5),(2,-3.3,-.56),(3.6,-4.88,-1),(5,-5.7,-1.46),
                    (6,-6.49,-1.92),(7.7,-6.92,-2.36),(9,-7.2,-2.7),
                    (9.5,-7.23,-2.95),(9.8,-7.23,-3)],1.42)
    else:
        sweep("rubber",[(-7,side*3,-.5,3.23,2.72),(-5,side*3,-.4,3.67,2.53),
                         (-2.8,side*3.1,0,4.37,2.1),(.1,side*3.1,.08,4.4,1.95),
                         (1.39,side*2.77,.2,3.98,1.45),(2.33,side*2.48,.1,3.27,.83)],22)
        box("enamel",(-2,side*4.68,.22),(5.85,.89,7.25),.39)
        for i in range(4):
            z = 3.18-2.05*i
            d = (0,.24,.12,-.33)[i]
            finger([(0,3.1,z),(1.57,2.88,z),(2.77+d,2.21,z),
                    (3.19+d,.9,z-.06),(3.2+d,-.38,z-.13),(2.7+d,-1.58,z-.26),
                    (1.48+d,-2.19,z-.36),(.61+d,-2.26,z-.45),(.32+d,-2.24,z-.5)],
                   (1,1,.97,.88)[i])
            box("enamel",(.59,4.51*side,z),(2.61,1.09,1.77),.44,(0,0,-13*side))
            box("enamel",(2.29,3.46*side,z),(1.74,.65,1.43),.3,(0,0,-39*side))
        # Thumb crosses the rear of the handle, meeting the index finger.
        finger([(-5,2,1.47),(-4.4,.51,2.63),(-3.71,-.86,3.34),
                (-2.78,-1.91,3.63),(-1.85,-2.4,3.93),(-.58,-2.51,4.18),
                (.49,-2.47,4.19),(1,-2.48,4.15),(1.27,-2.48,4.04)],1.22)
        box("dark",(-2.87,side*5.14,.3),(2.64,.46,4.64),.23)
        for i in range(3):
            box("orange",(-3.52+i*.65,side*5.4,.51),(.37,.15,2.3-.43*i),.04,(0,14,0))


def handle(x=0):
    sweep("rubber",[(x,0,z,a,b) for z,a,b in
        [(-6.34,2.57,1.74),(-5.84,2.69,1.85),(-5.14,2.31,1.64),(-3,2.3,1.61),
         (1,2.18,1.48),(4.13,2.12,1.46),(5.24,2.65,1.75),(6.15,2.8,1.77)]],20,(1,0,0))
    box("dark",(x,0,-6.25),(5.33,3.75,.77),.33)
    box("steel",(x,0,5.79),(5.54,3.61,.91),.22)


def hardware(front):
    handle()
    handle(front)
    # Trigger shoe and protective bow.
    box("steel",(4,0,2.03),(4.56,1.04,.46),.22)
    box("steel",(6.43,0,4.49),(.61,1,5),.22,(0,9,0))
    box("orange",(3.74,0,4.42),(.54,.79,2.56),.14,(0,-9,0))
    box("dark",(front,0,6.28),(7.24,4.27,1.44),.35)
    for d in (-1,1):
        for x in (front-2,front+2):
            bolt(x,2.1*d,6.3,d)


def optic(x, y, z, base, color, radius=2.42):
    # The entire sight line is hollow; ADS uses the camera's own reticle.
    box("steel",(x,y,base+.43),(6,4.72,.86),.25)
    top = z-radius+.46
    if top>base+.67:
        box("dark",(x,y,(base+.67+top)/2),(4.8,3.74,top-base-.67),.28)
    ring("dark",x,4.6,z,radius,radius-.52,y)
    ring("steel",x-2.28,.6,z,radius+.07,radius-.49,y)
    ring("rubber",x-2.67,.42,z,radius-.04,radius-.57,y)
    ring(color,x+.55,.25,z,radius+.05,radius-.12,y)
    for d in (-1,1):
        cyl("steel",(x,y+d*(radius-.1),z),(x,y+d*(radius+.68),z),.87,24)
        cyl("rubber",(x,y+d*(radius+.58),z),(x,y+d*(radius+.93),z),.75,24)
        bolt(x,y+d*(radius+.9),z,d)
        box(color,(x-2.89,y+d*(radius-.33),z),(.07,.21,.56),.02)
    box(color,(x-2.89,y,z-radius+.32),(.07,.42,.26),.02)


def rifle():
    part("Rifle")
    hardware(27)
    box("dark",(7.1,0,9.7),(29.6,5.45,7.56),.86)
    box("painted",(6.93,0,10.72),(28.89,5.67,5.82),.79)
    box("steel",(12.77,0,6.43),(8.97,4.31,3.17),.45)
    box("rubber",(-7.07,0,9.66),(2.43,5.22,6.31),.83)
    box("steel",(-10.2,0,9.61),(6.87,3.53,3.78),.63)
    box("dark",(-14,0,9.32),(5,4.15,4.73),.48)
    for d in (-1,1):
        box("steel",(4.14,d*2.86,10.6),(14.43,.37,2.37),.18)
        box("rubber",(3.85,d*3.05,10.69),(11.3,.24,1.29),.1)
        box("zinc",(2.85,d*3.17,10.64),(7.3,.18,.83),.06)
        box("dark",(-1,d*3.41,10.68),(2.32,1.13,1.51),.21)
        for x in (-5.25,13,19.5):
            for z in (8.83,12.49):
                bolt(x,d*2.8,z,d)
        for i in range(4):
            box("orange",(14.5+i*1.13,d*2.85,10.55),(.64,.16,2.76),.05,(0,25,0))
        bolt(-1,d*2.71,7.61,d,.55)
        box("orange",(.02,d*2.93,7.35),(2.08,.42,.56),.13,(0,14,0))
    box("dark",(32.21,0,10),(22.81,5.04,6.33),.92)
    for d in (-1,1):
        box("steel",(32,d*2.45,9.77),(20.94,.37,3.91),.17)
        for i in range(9):
            box("rubber",(24+i*2.04,d*2.67,9.8),(1.17,.23,2.7),.12,(0,20,0))
    box("dark",(18.28,0,13.43),(50,3.17,.67),.13)
    for i in range(31):
        box("steel",(-5.43+i*1.57,0,13.92),(1,3.34,.66),.13)
    optic(5,0,17,14.01,"signal")
    ring("steel",43.63,2.22,10,3.08,.81)
    ring("orange",45.51,1.57,10,2.29,.81)
    ring("dark",51,11.44,10,1.56,.81)
    ring("steel",56.2,2.53,10,1.98,.81)
    ring("dark",61,8,10,2.31,.81)
    for i in range(4):
        ring("steel",58.5+i*1.58,.45,10,2.42,2.09)

    part("Mag")
    box("dark",(0,0,0),(6.75,3.24,15),.53,(0,-6,0))
    box("rubber",(.78,0,-7.55),(7.06,3.53,1.28),.31,(0,-6,0))
    box("orange",(.59,0,-5.83),(6.88,3.44,1.18),.17,(0,-6,0))
    for d in (-1,1):
        for i in range(3):
            box("steel",(-1.76+1.85*i,d*1.61,.11),(.63,.24,9.12),.11,(0,-6,0))


def rocket():
    part("Rocket")
    hardware(30)
    # Salvaged agricultural pressure jacket with protective crash hoops. The
    # short lateral outrigger leaves the left side of the sight unobstructed.
    box("dark",(10.5,0,7.36),(31,5.6,2.77),.44)
    ring("dark",20,74,14,6.54,5.54,sides=48)
    ring("oxblood",18,64,14,6.69,6.43,sides=48)
    ring("rubber",-12.8,7.3,14,7.45,6.51)
    for x in (-9.1,-3,19.5,34.1,50):
        ring("steel",x,1.87,14,7.2,6.47)
        for i in range(10):
            a = i*tau/10
            box("dark",(x,7.23*cos(a),14+7.23*sin(a)),(1.46,.44,1),.1,(i*36,0,0))
    for x in (-15.61,21.74,46.94,48.15):
        ring("old_paint",x,.68,14,7.59 if x<0 else 6.81,6.61)
    ring("dark",54.4,6.8,14,7.38,6.24)
    ring("rubber",56,4,14,7.91,5.51)
    # Split, bolted sight cradle, lower ranging tube and safety lever.
    box("steel",(7,7.5,12.12),(11.64,11.67,1.94),.44)
    box("dark",(7,7.82,10.44),(10.23,9.52,1.73),.37)
    box("old_paint",(7,11.98,10.4),(7.63,1.91,.54),.14)
    optic(5,11,16,12.87,"signal",2.63)
    ring("steel",12.3,6.44,16,2.21,1.65,11)
    ring("rubber",15.77,1.37,16,2.34,1.65,11)
    for i in range(4):
        ring("dark",10.18+i*.9,.52,16,2.32,2.11,11)
    ring("dark",8,15.1,9.41,1.36,.6,9)
    ring("steel",.21,.89,9.41,1.44,.68,9)
    cyl("signal",(.01,9,9.41),(.2,9,9.41),.67)
    for d in (-1,1):
        for x in (-7.16,18.13,32.53):
            box("steel",(x,d*6.66,14),(4.5,1.32,3.54),.29)
            for i in (-1,1):
                bolt(x+i,7.3*d,14,d,.55)
        box("rubber",(26.24,d*6.46,14),(9.83,.77,4.38),.33)
        for i in range(6):
            box("old_paint",(22.8+i*1.41,d*6.89,14),(.65,.19,3.03),.06,(0,29,0))
    sweep("rubber",[(1.94,9.02,10,.37,.37),(.87,8.52,8.38,.36,.36),
                    (1.66,6.14,6.83,.34,.34),(3.64,2.07,6.88,.36,.36)],12)
    box("dark",(7.61,0,20.83),(16,4.64,1.32),.43)
    box("rubber",(7.61,0,21.54),(14.78,3.66,.47),.14)
    for i in range(6):
        box("steel",(2+i*2.13,0,21.78),(.76,3.05,.26),.11)


def laser():
    part("Laser")
    hardware(28)
    # Insulated flux chamber with a radial fin pack and paired bus lines.
    box("dark",(5,0,10.94),(29.51,7.88,9.32),1.46)
    box("white",(-6.5,0,11.11),(6,8.42,9.77),1.27)
    box("steel",(-9.43,0,11.14),(.72,5.52,6.27),.31)
    box("dark",(-9.77,0,11.14),(.21,4.97,5.36),.07)
    for i in range(5):
        box("cyan" if i<4 else "steel",(-9.91,0,9.21+i*.91),(.11,3.32,.37),.05)
    box("white",(10,0,11),(13.88,8.46,9.86),1.28)
    box("steel",(5,0,15.88),(20,4.42,1.26),.34)
    for d in (-1,1):
        box("rubber",(9.85,d*4.2,11),(11.1,.33,5.34),.16)
        for i in range(6):
            box("steel",(5.88+i*1.56,d*4.47,11),(.95,.44,4.87),.21,(0,17,0))
            box("cyan",(5.88+i*1.56,d*4.69,11),(.31,.17,3.86),.06,(0,17,0))
        for x in (4.42,15.44):
            for z in (7.94,14.07):
                bolt(x,d*4.19,z,d)
        cyl("steel",(.13,d*2,11),(.13,d*5.58,11),2.71,30)
        cyl("brass",(.13,d*5.54,11),(.13,d*5.92,11),2.41,30)
        cyl("dark",(.13,d*5.88,11),(.13,d*6.21,11),2.05,30)
        cyl("cyan",(.13,d*6.18,11),(.13,d*6.26,11),1.48,30)
        cyl("dark",(.13,d*6.22,11),(.13,d*6.46,11),.97,8)
        sweep("brass",[(-5,d*3.1,13.43,.41,.41),(-3.71,d*5,14.42,.41,.41),
                       (-1,d*5,14.56,.41,.41),(2,d*5,14.56,.41,.41),
                       (4,d*3.42,13.5,.41,.41)],16)
    optic(3.96,0,20,16.3,"cyan",2.8)
    ring("dark",38,40,11,3.33,1.42)
    ring("cyan",34,33,11,3.48,3.21)
    box("dark",(29.1,0,7.31),(23,3.44,2.33),.52)
    for i in range(11):
        x = 19.27+i*2.78
        ring("steel",x,1.55,11,4.38,3.17)
        ring("brass",x,.69,11,4.47,4.21)
    for i in range(4):
        a = tau*(i+.5)/4
        box("white",(33.44,4.33*cos(a),11+4.33*sin(a)),(34.56,1.34,2.94),.48,(i*90+45,0,0))
        box("dark",(34,4.99*cos(a),11+4.99*sin(a)),(28.3,.32,.98),.13,(i*90+45,0,0))
    ring("white",50,4.76,11,5.32,3)
    ring("dark",54,4.21,11,4.59,2.92)
    ring("cyan",56.2,.87,11,4.32,2.92)
    ring("steel",58.89,4.22,11,4.78,1.3)
    ring("cyan",60.93,.12,11,2.86,1.62)
    for i in range(8):
        a = tau*i/8
        box("dark",(58.88,4.72*cos(a),11+4.72*sin(a)),(4.08,.72,1.53),.31,(45*i,0,0))


def desert_eagle():
    part("DesertEagle")
    handle()
    # The long fixed barrel has a flat top and broad, tapering shoulders.
    # Loft directly along X to retain the facets at the muzzle.
    def jacket(mat, stations):
        verts, faces = [], []
        for i,(x,width,base,top,flat) in enumerate(stations):
            for y,z in ((width-.27,base),(width,base+.27),(width,top-.91),(flat,top),
                        (-flat,top),(-width,top-.91),(-width,base+.27),(.27-width,base)):
                verts.append((x,y,z))
            if i:
                for j in range(8):
                    a,b = (i-1)*8+j,(i-1)*8+(j+1)%8
                    faces.append((a,b,b+8,a+8))
        faces.extend((tuple(reversed(range(8))),tuple(range(len(verts)-8,len(verts)))))
        s.prism(group,mat,verts,faces)

    jacket("zinc",[(-4.46,1.62,6.66,9.34,.91),(-4.13,1.89,6.32,9.73,1.18),
                   (7.55,1.89,6.32,9.73,1.18),(7.85,1.75,6.43,9.6,1.06)])
    jacket("steel",[(7.65,1.78,6.4,9.52,1),(8.16,1.78,6.4,9.52,1)])
    jacket("zinc",[(8.02,1.81,6.22,9.68,1.12),(9.6,1.81,6.22,9.68,1.12),
                   (11.1,1.58,6.22,9.6,.93),(22.42,1.44,6.46,9.53,.86),
                   (22.63,1.27,6.59,9.35,.75)])
    ring("dark",22.76,.48,8,1.08,.68,sides=24)
    ring("zinc",22.94,.12,8,.96,.69,sides=24)
    cyl("rubber",(22.61,0,8),(22.66,0,8),.7,24)
    box("steel",(9,0,5.94),(25.26,3.49,1.01),.24)
    box("dark",(15.54,0,5.4),(11.63,2.68,.65),.18)
    box("steel",(15.23,0,9.71),(13.74,1.72,.48),.13)
    for i in range(8):
        box("dark",(9.36+1.53*i,0,9.94),(.52,1.76,.12),.045)
    box("dark",(21.44,0,10.11),(.83,.53,.63),.09)
    # Cutout, slide serrations, thumb safeties and exposed hammer.
    box("dark",(5,-1.79,8.14),(3.82,.27,1.24),.12)
    box("steel",(5.35,-1.93,8.15),(2.96,.15,.86),.07)
    box("dark",(-4.53,0,7.83),(.35,2.38,1.98),.11)
    box("steel",(-4.98,0,7.94),(1.22,1.06,2.39),.24,(0,18,0))
    box("dark",(-5.62,0,8.95),(1.66,1.06,.65),.16,(0,18,0))
    for d in (-1,1):
        for i in range(7):
            box("steel",(-3.59+.49*i,1.9*d,7.68),(.22,.12,2.13),.04,(0,15,0))
        box("dark",(-2.68,d*1.97,8.53),(2.16,.49,.61),.1,(0,-15,0))
        bolt(-2.03,2.22*d,8.68,d,.31)
        box("orange",(-.88,d*1.95,8.61),(.34,.12,.36),.06)
        bolt(2.58,d*1.76,5.92,d,.37)
        box("dark",(4.67,d*1.78,5.93),(2.37,.19,.48),.08)
        for i in range(3):
            box("orange",(12.16+i*.69,d*1.59,8.12),(.31,.13,1.27),.05,(0,29,0))
    # Square guard and curved trigger just in front of GripR's index finger.
    box("steel",(4.52,0,1.86),(5.07,1.28,.52),.13)
    box("steel",(7.09,0,3.71),(.64,1.29,4.12),.14,(0,8,0))
    sweep("dark",[(4.53,0,5.52,.42,.42),(4.29,0,4.5,.4,.36),
                  (4.45,0,3.54,.4,.31),(5.12,0,2.78,.31,.26)],12,(0,1,0))
    # Low, open reflex hood with amber registration marks and a 3 cm
    # clear window. The in-game reticle is centred on (0,0,12).
    box("dark",(0,0,10.03),(4.43,4.16,.83),.18)
    box("steel",(-.56,0,10.48),(2.87,4.02,.42),.1)
    outer = [(2.14,10.16),(2.14,13.11),(1.42,13.83),(-1.42,13.83),
             (-2.14,13.11),(-2.14,10.16)]
    inner = [(1.58,10.16),(1.58,12.89),(1.14,13.33),(-1.14,13.33),
             (-1.58,12.89),(-1.58,10.16)]
    outline = outer+inner[::-1]
    n = len(outline)
    verts = [(x,y,z) for x in (.21,1.33) for y,z in outline]
    faces = [(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)]
    for i in range(5):
        faces.extend([(i,n-1-i,n-2-i,i+1),(n+i,n+i+1,2*n-2-i,2*n-1-i)])
    s.prism(group,"dark",verts,faces)
    for d in (-1,1):
        box("signal",(.18,1.87*d,12),(.07,.29,.14),.022)
        bolt(-.88,d*2.07,10.09,d,.29)
    box("orange",(-2.25,0,10.07),(.1,1.47,.2),.03)


def reload_parts():
    # Centre pivots let a hand carry each part without another wrist offset.
    part("EagleMag")
    # The body fits inside the narrowest oval section of the pistol grip.
    box("steel",(0,0,-.1),(3.4,1.54,9.46),.26)
    box("dark",(0,0,-5.01),(4.8,3.3,.98),.18)
    for d in (-1,1):
        box("orange",(0,d*1.66,-5.17),(3.26,.08,.18),.03)
        box("dark",(0,d*.79,-.48),(2.54,.14,7.23),.06)
        for x in (-.78,.78):
            box("steel",(x,d*.88,-.43),(.31,.12,6.32),.04)
        box("dark",(-.42,d*.68,4.61),(2.21,.28,.91),.13,(d*14,0,0))
    for i in range(5):
        cyl("dark",(-1.68,0,2.72-1.29*i),(-1.75,0,2.72-1.29*i),.24,12)
    cyl("brass",(-1.66,0,4.85),(.68,0,4.85),.65,18)
    sweep("steel",[(.63,0,4.85,.61,.61),(1.08,0,4.85,.59,.59),
                   (1.53,0,4.85,.39,.39),(1.71,0,4.85,.16,.16)],18)

    part("Cell")
    box("dark",(0,0,-.18),(4.94,2.87,7.3),.36)
    box("white",(0,0,-3.52),(5.4,3.2,1.36),.31)
    box("steel",(0,0,3.33),(5.18,3.08,.66),.17)
    box("dark",(0,0,-4.05),(3.82,2.32,.3),.12)
    for x in (-1.48,0,1.48):
        cyl("brass",(x,0,3.59),(x,0,4.2),.49,16)
        cyl("cyan",(x,0,3.58),(x,0,3.83),.66,16)
        for d in (-1,1):
            box("steel",(x,1.46*d,.09),(1.14,.19,5.02),.09)
            box("cyan",(x,1.55*d,.08),(.55,.1,4.47),.04)
            box("dark",(x,1.61*d,-3.48),(.88,.06,.57),.01)
            box("cyan",(x,1.65*d,-3.48),(.57,.04,.26),.01)
    for d in (-1,1):
        box("brass",(2.46*d,0,.19),(.21,1.74,5.72),.09)
        box("dark",(2.53*d,0,.19),(.15,.92,5.26),.07)

    part("RocketRound")
    # The widest retaining band clears the launcher's 5.51 cm inner radius.
    cyl("steel",(-12.7,0,0),(6.2,0,0),4.26,32)
    sweep("oxblood",[(5.72,0,0,4.44,4.44),(8.36,0,0,4.39,4.39),
                     (10.62,0,0,3.71,3.71),(12.87,0,0,2.19,2.19)],32)
    sweep("old_paint",[(12.77,0,0,2.26,2.26),(13.67,0,0,1.33,1.33),
                       (14,0,0,.68,.68)],32)
    for x in (-10.66,4.28):
        ring("dark",x,1.42,0,4.8,4.14,sides=32)
        ring("old_paint",x,.37,0,4.81,4.62,sides=32)
    ring("old_paint",7.54,.61,0,4.53,4.19,sides=32)
    ring("dark",-12.89,2.22,0,4.57,2.97,sides=32)
    ring("steel",-13.7,.56,0,3.89,2.78,sides=32)
    ring("old_paint",-12.98,.39,0,3.06,2.58,sides=32)
    cyl("dark",(-12.82,0,0),(-12.64,0,0),2.77,32)
    for i in range(8):
        a = tau*i/8
        box("dark",(-5.21,4.27*cos(a),4.27*sin(a)),(7.8,.48,1.28),.18,(i*45,0,0))
        box("old_paint",(-5.21,4.5*cos(a),4.5*sin(a)),(4.8,.12,.48),.05,(i*45,0,0))


def knife():
    part("Knife")
    handle()
    box("dark",(0,0,6.52),(8.64,3.6,.93),.41)
    box("orange",(-.15,0,6.07),(7.46,3.21,.37),.12)
    for d in (-1,1):
        bolt(.31,d*1.73,5.72,d,.45)
    # Differential grind. A dark false edge and broad bright cutting plane
    # run to a single clipped tip. Slight twist gives a clear profile in hand.
    stations = [(6.85,-2.16,2.2,.52),(8.86,-2.23,2.16,.52),(10,-2.19,2.66,.49),
                (19.8,-1.74,3.73,.46),(23.1,-.28,4.08,.42),(26.3,.82,4.21,.36),
                (29.22,1.65,3.94,.27),(31.33,2.23,3.5,.18),(33.63,2.75,2.88,.041)]
    verts = []
    for z,a,b,t in stations:
        for u,v in ((0,-.55),(.12,-1),(.62,-1),(1,0),(.62,1),(.12,1),(0,.55)):
            verts.append((a+(b-a)*u,t*v,z))
    for i,mat in enumerate(("zinc","steel","zinc","zinc","steel","zinc","dark")):
        faces = [(j*7+i,j*7+(i+1)%7,j*7+(i+1)%7+7,j*7+i+7) for j in range(len(stations)-1)]
        if i==0:
            faces += [tuple(reversed(range(7))),tuple(range(len(verts)-7,len(verts)))]
        s.prism(group,mat,verts,faces)
    for d in (-1,1):
        box("dark",(-.37,.47*d,15.09),(.45,.11,10.76),.05,(d*.22,4,0))
        box("orange",(-.63,.546*d,11.58),(.25,.06,2.46),.02,(0,4,0))
    for i in range(6):
        box("steel",(-2.2+.034*i,0,9.33+i*.78),(.66,.79,.43),.12,(0,-24,0))
    geo = s.groups[group]
    a = radians(28)
    geo.vertices = [(x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),z) for x,y,z in geo.vertices]


def reticles():
    # Thin, single-sided marks facing the eye at -X. The dark layer sits
    # half a millimetre behind the luminous strokes to hold up against sky.
    def stroke(y,z,width,height,roll=0):
        c,a = cos(radians(roll)),sin(radians(roll))
        for mat,x,pad in layers:
            w,h = width/2+pad,height/2+pad
            verts = [(x,y+c*u-a*v,z+a*u+c*v) for u,v in ((-w,-h),(-w,h),(w,h),(w,-h))]
            s.prism(group,mat,verts,[(0,1,2,3)])

    for weapon in ("Rifle","Rocket","Laser","DesertEagle"):
        part(weapon+"Sight")
        color = "cyan" if weapon=="Laser" else "signal"
        layers = (("dark",.025,.075),(color,-.025,0))
        for mat,x,pad in layers:
            r = .115+pad
            verts = [(x,r*cos(i*tau/12),-r*sin(i*tau/12)) for i in range(12)]
            s.prism(group,mat,verts,[tuple(range(12))])
        for d in (-1,1):
            if weapon=="DesertEagle":
                stroke(.39*d,-.39,.77,.14,-45*d)
            else:
                stroke(.74*d,0,.76,.14)
                if weapon=="Laser":
                    stroke(0,.74*d,.14,.76)
                if weapon=="Rocket":
                    stroke(.99*d,0,.14,.54)
        if weapon=="Rocket":
            stroke(0,-.49,.68,.14)
            stroke(0,-.92,.34,.14)


def flash():
    part("Flash")
    sweep("warm",[(0,0,0,.36,.36),(2,0,0,1.55,1.55),(6.1,0,0,1.2,1.2),(13,0,0,.04,.04)],12)
    for i in range(9):
        a = tau*i/9
        r = 2.5+.88*(i%3)
        sweep("signal",[(1,0,0,.29,.29),(2.8,1.6*cos(a),1.6*sin(a),.63,.63),
                        (4+i%4,r*cos(a),r*sin(a),.05,.05)],6)


def build(hands_only=False, parts=None):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.scene.unit_settings.system = "METRIC"
    OUT.mkdir(parents=True,exist_ok=True)
    for left in (True,False):
        glove(left,"Support" if left else "Grip")
        glove(left,"Open")
    if not hands_only:
        rifle()
        rocket()
        laser()
        knife()
        flash()
    for left in (True,False):
        glove(left,"Rest")
    if not hands_only:
        desert_eagle()
        reload_parts()
        reticles()
    selected = {"FP_"+p for p in parts} if parts else set(s.groups)
    if not selected.issubset(s.groups):
        raise ValueError("Unknown Arsenal parts: "+str(selected-set(s.groups)))
    coll = collection("First person")
    mats, objects = {}, {}
    spec = dict(units="cm", axes="Unreal", groups=[],
                rifle=dict(muzzle=[65,0,10],support=[27,0,0],mag=[13,0,-.5],sight=[0,0,17]),
                rocket=dict(muzzle=[58,0,14],support=[30,0,0],sight=[0,-11,16],round=[-3,0,14]),
                laser=dict(muzzle=[61,0,11],support=[28,0,0],sight=[0,0,20],cell=[12,0,7.8]),
                desert_eagle=dict(muzzle=[23,0,8],sight=[0,0,12],mag=[0,0,-1.6]))
    sockets = {"FP_Rifle": "rifle", "FP_Rocket": "rocket", "FP_Laser": "laser",
               "FP_DesertEagle": "desert_eagle"}
    for name,g in s.groups.items():
        if name not in selected:
            continue
        for key in g.slots:
            if key not in mats:
                mats[key] = build_material(key,PALETTE[key])
        obj = make_part(name,g,(0,0,0),coll,mats,{k:22 for k in g.slots},smooth=True)
        objects[name] = obj
        mesh = obj.data
        if mesh.validate(verbose=True):
            raise RuntimeError("Invalid faces on "+name)
        mesh.calc_loop_triangles()
        if any(t.area<=1.e-12 for t in mesh.loop_triangles):
            raise RuntimeError("Degenerate triangle on "+name)
        local = [(x,-y,z) for x,y,z in g.vertices]
        if name.endswith("Sight"):
            if len(g.slots)!=2 or any(p.normal.x>-.999 for p in mesh.polygons):
                raise RuntimeError("Reticle must face the eye and use two materials on "+name)
            if any(max(abs(y),abs(z))>1.25 for _,y,z in local):
                raise RuntimeError("Reticle exceeds the sight window on "+name)
        if name in sockets:
            # The centre and a 1 cm margin must see through the whole mesh.
            _,y,z = spec[sockets[name]]["sight"]
            tree = BVHTree.FromPolygons(local,g.faces)
            for dy in (-1,0,1):
                for dz in (-1,0,1):
                    if tree.ray_cast((-100,y+dy,z+dz),(1,0,0))[0] is not None:
                        raise RuntimeError("Obstructed sight on "+name)
        bounds = [[round(extreme(axis),4) for axis in zip(*local)] for extreme in (min,max)]
        export_part(obj,[],OUT)
        spec["groups"].append(dict(name=name,file=name+".fbx",pivot=[0,0,0],
                                   bounds=bounds,materials=g.slots,triangles=len(mesh.loop_triangles)))
    if hands_only or parts:
        original = json.loads((OUT/"layout.json").read_text(encoding="utf-8"))
        groups = {g["name"]:g for g in original["groups"]}
        groups.update({g["name"]:g for g in spec["groups"]})
        original["groups"] = list(groups.values())
        for part_name,key in sockets.items():
            if part_name in selected:
                original[key] = spec[key]
        spec = original
    (OUT/"layout.json").write_text(json.dumps(spec,indent=2)+"\n",encoding="utf-8")
    print("ASHFARM_ARSENAL_BUILT",len(objects))
    return objects


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    select = parser.add_mutually_exclusive_group()
    select.add_argument("--hands-only",action="store_true")
    select.add_argument("--parts",nargs="+")
    args = parser.parse_args(sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else [])
    build(args.hands_only,args.parts)
