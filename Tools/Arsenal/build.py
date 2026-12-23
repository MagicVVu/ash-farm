"""Blender background build for Greyline's first person kit, in centimetres.
The source is right handed: forward +X, left +Y, up +Z. FBX flips Y for UE.
"""
from pathlib import Path
from math import sin, cos, tau, radians
import sys
import json

import bpy
from mathutils import Vector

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


def glove(left, open_hand):
    part(("Open" if open_hand else "Support" if left else "Grip") + ("L" if left else "R"))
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
        sweep("rubber",[(-2,0,0,2.7,3.25),(0,0,0,2.8,3.3),(2,0,.4,2.55,3.8),
                        (5,0,.64,2.21,4.44),(8,0,.25,1.81,4.5),(10,0,-.25,1,3.85)],22)
        box("enamel",(4.8,0,2.53),(6.1,6.9,.75),.36,(0,5,0))
        box("dark",(4.4,0,2.97),(3.6,3.5,.32),.15,(0,5,0))
        for i in range(3):
            box("orange",(3.65+.65*i,0,3.23-.05*i),(.34,2.1-.35*i,.17),.04,(0,5,18))
        for i,length in enumerate((8.8,9.45,8.66,6.8)):
            y = -3.1+i*2.08
            w = (1,.99,.96,.85)[i]
            finger([(8.5+length*t, y*(1+.58*t),.35-1.42*t-1.77*t*t-(i*.11)*t)
                    for t in (0,.24,.37,.45,.65,.76,.9,.97,1)],w)
            box("enamel",(7.7,y*side,1.96),(2.65,1.84,.93),.4,(0,18,0))
            box("enamel",(10.47,y*side*1.14,.85),(1.85,1.49,.73),.32,(0,18,side*y*3))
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


def flash():
    part("Flash")
    sweep("warm",[(0,0,0,.36,.36),(2,0,0,1.55,1.55),(6.1,0,0,1.2,1.2),(13,0,0,.04,.04)],12)
    for i in range(9):
        a = tau*i/9
        r = 2.5+.88*(i%3)
        sweep("signal",[(1,0,0,.29,.29),(2.8,1.6*cos(a),1.6*sin(a),.63,.63),
                        (4+i%4,r*cos(a),r*sin(a),.05,.05)],6)


def build(hands_only=False):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.scene.unit_settings.system = "METRIC"
    OUT.mkdir(parents=True,exist_ok=True)
    for left in (True,False):
        glove(left,False)
        glove(left,True)
    if not hands_only:
        rifle()
        rocket()
        laser()
        knife()
        flash()
    coll = collection("First person")
    mats, objects = {}, {}
    spec = dict(units="cm", axes="Unreal", groups=[],
                rifle=dict(muzzle=[65,0,10],support=[27,0,0],mag=[13,0,-.5],sight=[0,0,17]),
                rocket=dict(muzzle=[58,0,14],support=[30,0,0],sight=[0,-11,16]),
                laser=dict(muzzle=[61,0,11],support=[28,0,0],sight=[0,0,20]))
    for name,g in s.groups.items():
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
        bounds = [[round(extreme(axis),4) for axis in zip(*local)] for extreme in (min,max)]
        export_part(obj,[],OUT)
        spec["groups"].append(dict(name=name,file=name+".fbx",pivot=[0,0,0],
                                   bounds=bounds,materials=g.slots,triangles=len(mesh.loop_triangles)))
    if hands_only:
        original = json.loads((OUT/"layout.json").read_text(encoding="utf-8"))
        updates = {g["name"]:g for g in spec["groups"]}
        assert set(updates) == {"FP_GripR","FP_SupportL","FP_OpenL","FP_OpenR"}
        original["groups"] = [updates.get(g["name"],g) for g in original["groups"]]
        spec = original
    (OUT/"layout.json").write_text(json.dumps(spec,indent=2)+"\n",encoding="utf-8")
    print("ASHFARM_ARSENAL_BUILT",len(objects))
    return objects


if __name__ == "__main__":
    build(hands_only="--hands-only" in sys.argv)
