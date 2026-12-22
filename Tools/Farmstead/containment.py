"""Blender background export of the Greyline 05. Local X points south and Y east, centimetres."""
from pathlib import Path
import sys, bpy
from math import sin,cos,pi,tau,sqrt
from mathutils import Vector as V
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/"M04/Warehouse"))
from build_station import Station,bake_labels,make_part,export_part,collection
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system="METRIC"
out=here.parents[1]/"Saved/Containment"
out.mkdir(exist_ok=True)
s=Station()
def box(m,x,y,z,w,d,h,b=2,a=0):
    s.box(g,m,(x,y,z),(w,d,h),bevel=b,rot=(0,0,a))
def rod(m,a,b,r,k=12):s.cyl(g,m,a,b,r,k)
def tin(m,x,y,z,r,h):rod(m,(x,y,z),(x,y,z+h),r,24)
def line(m,pts,r):
    for a,b in zip(pts,pts[1:]):rod(m,a,b,r)
def loop(m,x,y,z,r,t,n=32):
    line(m,[(x+r*cos(tau*i/n),y+r*sin(tau*i/n),z) for i in range(n+1)],t)
def label(x,y,z,t,h=12,m="bone"):
    s.text(g,m,t,(x,y,z),h)
def surface(m,rings):
    n=len(rings[0])
    faces=[tuple(reversed(range(n)))]
    for i in range(len(rings)-1):
        for j in range(n):
            a=i*n+j;b=i*n+(j+1)%n
            faces.append((a,b,b+n,a+n))
    faces.append(tuple(range(n*(len(rings)-1),n*len(rings))))
    s.groups[g].append(m,[tuple(v) for ring in rings for v in ring],faces)
def lathe(m,rows,n=32):
    surface(m,[[(x+w*cos(j*tau/n),y+d*sin(j*tau/n),z) for j in range(n)] for x,y,z,w,d in rows])
def oval(m,x,y,z,w,d,h):
    lathe(m,[(x,y,z+h*sin(t),w*cos(t),d*cos(t)) for t in [(i-8)*pi/16 for i in range(1,16)]],24)
def strand(m,points,n=12):
    # Interpolate the locks and braids through their sculpted control points.
    knots=[V(q) for q in points]
    path=[]
    ext=[knots[0],*knots,knots[-1]]
    for a,b,c,d in zip(ext,ext[1:],ext[2:],ext[3:]):
        for j in range(5):
            t=j/5
            path.append(b+.5*t*((c-a)+t*(2*a-5*b+4*c-d+t*(3*b-a-3*c+d))))
    path.append(knots[-1])
    pts=[p.xyz for p in path];rings=[];u=V((0,1,0))
    for i,p in enumerate(pts):
        t=(pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]).normalized()
        if abs(t.dot(u))>.985:u=V((1,0,0))
        v=t.cross(u).normalized();u=v.cross(t).normalized()
        rings.append([p+max(.3,path[i].w)*(u*cos(j*tau/n)+v*sin(j*tau/n)) for j in range(n)])
    surface(m,rings)

def beam(m,a,b,w,h=None):s.beam(g,m,a,b,w,h)
def plate(m,points,t):
    u=[V(p) for p in points]
    normal=(u[1]-u[0]).cross(u[2]-u[0]).normalized()
    surface(m,[[p+normal*k for p in u] for k in (-t/2,t/2)])

# The spine follows an S curve, changing volume through shoulders and pelvis.
g="Vesper"
scale="abyss";ridge="scute";fin="opal"
strand(scale,[(48,13,565,50),(60,15,641,81),(52,14,733,67),(22,0,837,98),(15,4,905,79),(12,11,968,57),(-14,6,1044,49),(-45,-9,1090,46)],36)
for j in range(14):
    z=640+j*28
    x=57-3*j-max(0,j-10)*9
    r=[71,68,64,62,70,78,86,90,86,74,61,49,47,44][j]
    oval(ridge,x,10-r,z,r*.67,16,25)
    for side in (-1,1):
        strand(scale,[(x,4-r,z-10,4),(x+side*r*.55,9-r*.85,z,10),(x+side*r*.85,10-r*.43,z+16,5)],8)
for j in range(11):
    z=1030-j*42
    x=-27+j*9
    y=42+42*sin(j*pi/10)
    strand(fin,[(x,y,z,19),(x+35,y+28,z+34,20),(x+80,y+50,z+59,10),(x+110,y+55,z+63,1)])
    strand(ridge,[(x+8,y-12,z-22,18),(x+51,y+18,z+19,15),(x+92,y+37,z+33,1)])
# Skull is angled down and towards the courtyard.
strand(scale,[(-27,0,1087,47),(-54,-26,1091,64),(-79,-61,1067,48),(-99,-91,1038,33),(-110,-109,1022,22)],32)
strand(ridge,[(-44,-34,1052,33),(-80,-72,1022,24),(-109,-104,1001,14)])
for d in (-1,1):
    x=-63+d*40
    strand("horn",[(x,-28,1110,24),(x+17+d*17,0,1150,21),(x+64+d*31,31,1206,14),(x+96+d*36,34,1259,7),(x+102+d*37,27,1302,1)],20)
    strand(fin,[(x,-33,1112,13),(x+18+d*18,-6,1153,9),(x+66+d*31,23,1206,4),(x+95+d*35,28,1250,.4)])
    for j in range(3):
        strand(ridge,[(x,-42,1083-j*18,18),(x+43+d*27,-21,1103-j*21,15),(x+92+d*45,22,1140-j*31,1)])
    ex=-91+d*32;ey=-88-d*18
    oval(ridge,ex+5,ey+9,1069,24,21,19)
    strand("scute",[(ex-d*17,ey-6,1062,4),(ex,ey-7,1057,6),(ex+d*19,ey+8,1062,3)])
    oval("ink",ex,ey,1070,17,12,11)
    oval("aqua",ex,ey-9,1070,14,7,6)
    oval("ink",ex-2,ey-15,1070,1.6,1,5)
    strand(ridge,[(ex-d*19,ey-11,1073,3),(ex,ey-8,1081,9),(ex+d*22,ey+14,1099,5),(x+d*30,-8,1132,1)])
    oval("ink",-112+d*12,-126,1029,4,4,3)
    for j in range(6):
        a=-111+6*j+d*(14+j*2);b=-113+j*6-d*9
        strand("ivory",[(a,b,1017+j*4,3),(a,b-2,1008+j*4,1)])
    # Folded haunch, shin, hock and three hooked talons.
    strand(scale,[(49+d*39,13,664,43),(35+d*73,-32,667,58),(15+d*84,-80,699,42),(49+d*83,-51,598,25),(72+d*80,-12,539,15),(32+d*80,-57,508,19)],22)
    for j in range(3):
        a=32+d*80+(j-1)*13
        strand(ridge,[(a,-59,510,9),(a-13,-79,494,7),(a-18,-86,478,5)])
        strand("horn",[(a-18,-86,478,6),(a-21,-90,460,3),(a-17,-91,449,.5)])
    for k in range(2):
        h=875-k*112+d*19
        a=38+d*(90-k*9)
        strand(scale,[(26+d*53,0,h+18,35),(a,-3,h,34),(a+27,-45,h-67,21),(a-24,-99,h-86,18),(a-68,-110,h-106,11)],20)
        strand(ridge,[(a,-19,h-9,23),(a+23,-54,h-65,17),(a+54,-30,h-36,.8)])
        oval(ridge,a-77,-115,h-116,21,14,17)
        for j in range(4):
            q=a-77+(j-1.5)*10
            strand(scale,[(q,-116,h-117,6),(q-12,-128,h-128,5),(q-17,-131,h-151,4)])
            strand("horn",[(q-17,-131,h-151,4),(q-17,-130,h-161,3),(q-12,-128,h-169,.4)])
strand(fin,[(-93,-100,1067,5),(-68,-76,1113,11),(-44,-44,1154,13),(-6,-27,1201,6),(15,-19,1240,1)])
g="VesperTail"
strand(scale,[(55,15,627,68),(63,23,528,60),(67,18,441,46),(27,0,342,38),(-58,-33,288,26),(-135,-30,306,18),(-166,-17,367,12),(-137,-3,421,7),(-99,-6,412,1)],28)
for j in range(9):
    x=68-max(0,j-3)**2*3.7
    z=552-30*j
    strand(ridge,[(x+19,16,z,22),(x+47,13,z+5,17),(x+74,21,z+48,1)])
# Shingled scale fields: each plate is ridged along the midline.
def scales(path,n):
    for i,(x,y,z,r) in enumerate(path):
        for j in range(n):
            a=tau*(j+.5*(i%2))/n
            v=V((cos(a),sin(a),0))
            u=V((-sin(a),cos(a),0))
            c=V((x,y,z))+v*r
            w=r*3.5/n
            h=min(16,r*.32)
            verts=[c-u*w,c+V((0,0,h)),c+u*w,c-V((0,0,h*1.55))+v*5,c+v*7]
            s.groups[g].append("scute" if (i+j)%4 else "abyss",verts,[(k,4,(k+1)%4) for k in range(4)])
scales([(64-j*.15,20,555-15*j,63-2.2*j) for j in range(9)],13)
g="Vesper"
scales([(x,y,z,r) for (x,y,z,r) in [
(60,15,630,80),(60,15,648,80),(59,15,666,78),(57,14,684,74),(55,14,702,71),
(53,14,720,68),(51,13,738,69),(46,11,756,75),(41,8,774,81),(36,6,792,87),
(30,3,810,94),(26,1,828,98),(21,0,846,98),(18,1,864,94),(16,3,882,88),
(15,4,900,80),(14,6,918,73),(14,8,936,66),(13,10,954,60),(11,11,972,57),
(7,11,990,54),(1,10,1008,52),(-6,9,1026,50),(-14,6,1044,50)]],18)
for d in (-1,1):
    for k in range(4):
        h=880-15*k
        strand("scute",[(12+d*57,-49,h,12),(17+d*99,-32,h+12,17),(28+d*143,1,h+57,1)])
    for k in range(3):
        strand("opal",[(-47+d*28,-59,1108,9),(-9+d*52,-10,1149+k*13,8),(40+d*66,25,1178+k*18,.5)])
    strand("scute",[(-129+d*10,-121,1026,4),(-111+d*22,-99,1046,8),(-69+d*35,-68,1090,10),(-30+d*47,-27,1114,2)])
# Broader swept spines and overlapping shin shields.
for d in (-1,1):
    for j in range(6):
        a=15+d*84+j*6
        b=-80+j*7
        h=692-j*14
        strand(ridge,[(a+d*22,b-17,h,13),(a,b-36,h+6,17),(a-d*21,b-15,h-6,9)])
    for j in range(5):
        strand(ridge,[(-100+d*19,-106,1043+j*8,6),(-84+d*24,-76,1063+j*10,8),(-55+d*54,-30,1073+j*14,1)])
    strand("horn",[(-114+d*21,-127,1016,6),(-114+d*20,-133,1004,4),(-105+d*18,-135,991,1)])
    for j in range(4 if d>0 else 0):
        h=982-j*56
        plate("opal",[(47,49,h),(125,72,h+69),(161,90,h+78),(102,95,h+28),(79,83,h-16)],6)
for name in ("Vesper","VesperTail"):
    geo=s.groups[name]
    # Reserve space for yaw about the hip (off-centre), breathing, and drift.
    from math import hypot,tanh,radians
    tail=name=="VesperTail"
    def fit(p):
        x,y,z=p
        r=hypot(x,y)
        if r>151:
            margin=19 if tail else 32
            k=(151+margin*tanh((r-151)/margin))/r
            x*=k;y*=k
        return x-55,y-15,z-615
    geo.vertices=[fit(p) for p in geo.vertices]
    # Worst-case bound independent of animation phase. Yaw moves the hip offset
    # by the chord of its rotation. Pitch/roll can project part of Z into XY.
    tilt=radians(4 if tail else 1.4)
    drift=hypot(4,6)+2*hypot(55,15)*sin(radians(13 if tail else 4)/2)
    reach=max(hypot(x+55,y+15)+abs(z)*tilt+hypot(x,y)*(.5*tilt**2+(0 if tail else .017))
              for x,y,z in geo.vertices)+drift
    print("VESPER BOUNDS",name,reach)
    assert reach<218.6,(name,reach)
    assert min(z+615 for x,y,z in geo.vertices)>220 and max(z+615 for x,y,z in geo.vertices)<1340

g="Containment"
# Three ring floors, with a clear vertical aperture.
for level in range(3):
    z=500*level
    for d in (-1,1):
        box("alloy",d*435,0,z-20,390,1300,38,6)
        if not level or d>0:box("alloy",0,d*445,z-20,480,410,38,6)
        for j in range(-3,4):
            box("nickel",d*435,j*182,z,387,180,3,1)
        for j in range(-1,2):
            if not level or d>0:box("nickel",j*160,d*445,z,158,406,3,1)
        box("onyx",d*544,-613,z+210,146,121,458,12)
        box("porcelain",d*549,-676,z+227,115,30,410,9)
        box("gilt",d*541,-635,z+443,173,139,26,5)
        box("alloy",d*610,574,z+227,80,123,470,8)
        for j in (-1,1):
            box("warm",d*398,j*295,z+444,27,306,7)
            box("onyx",d*398,j*295,z+455,49,327,15,5)
        for j in range(-2,3):
            if not (d==-1 and level==1 and j in (-2,-1)):
                box("nickel",d*634,j*213,z+227,41,21,459,4)
        for h in (24,430):
            if not (d==-1 and level==1 and h==24):
                box("alloy",d*635,0,z+h,48,1290,45,6)
        box("alloy",d*425,632,z+225,399,35,453,7)
        box("onyx",d*453,610,z+231,48,34,398)
        box("warm",d*453,591,z+219,10,5,175)
    for j in (-1,1):
        box("onyx",j*254,-650,z+226,18,36,462)
    for h,m in ((-33,"gilt"),(-12,"alloy"),(11,"nickel")):
        if not level:box(m,0,-655,z+h,1124,54,22,4)
        else:
            for d in (-1,1):box(m,d*410,-655,z+h,313,54,22,4)
    for j in range(24):
        t=tau*j/24
        def at(r,k,h):return (r*cos(t+k*tau/24),r*sin(t+k*tau/24),z+h)
        if level and j>=12: continue
        plate("alloy",[at(230,0,-1),at(345,0,-1),at(345,1,-1),at(230,1,-1)],6)
        for r,m in ((232,"gilt"),(328,"gilt"),(340,"phosphor")):
            rod(m,at(r,0,3),at(r,1,3),2)
        if level:
            rod("gilt",at(244,0,0),at(244,0,108),3)
            for h in (45,106):rod("gilt",at(244,0,h),at(244,1,h),3)
        if level<2 and j>=12: continue
        rod("aqua",at(269,0,443),at(269,1,443),4)
        rod("onyx",at(269,0,457),at(269,1,457),12)
    if level:
        for d in (-1,1):
            for j in range(7):
                rod("gilt",(d*244,-j*102,z),(d*244,-j*102,z+108),3)
            for h in (45,107):rod("gilt",(d*244,0,z+h),(d*244,-648,z+h),3)
            for h,m in ((-15,"nickel"),(-32,"gilt")):
                box(m,d*235,-325,z+h,17,646,15)
            box("aqua",d*224,-325,z-20,5,580,5)
    # Lift, rear right.
    for x in (221,499):
        box("nickel",x,488,z+161,31,46,322,5)
        box("warm",x,463,z+161,6,3,191,1)
    box("onyx",360,492,z+324,319,54,53,6)
    label(360,462,z+325,"L0%d   /   LIFT"%(level+1),23,"bone")
    for x in (298,422): box("alloy",x,504,z+150,120,26,298,4)
    box("onyx",0,615,z+253,411,53,99,8)
    label(0,586,z+250,["INTAKE","ANALYSIS","OBSERVATORY"][level],39,"phosphor")
# Clear full-height, single-wall capsule with mechanical restraint hoops
g="StasisGlass"
for j in range(64):
    a=tau*j/64;b=tau*(j+1)/64
    s.groups[g].append("fluid",[(219*cos(t),219*sin(t),h) for t,h in ((a,164),(b,164),(b,1391),(a,1391))],[(0,1,2,3)])
g="Containment"
for h,r,k,m in [(0,235,36,"onyx"),(36,226,67,"alloy"),(103,234,14,"gilt"),(117,226,35,"nickel"),(152,224,13,"aqua"),(1384,224,15,"aqua"),(1399,237,35,"nickel"),(1434,250,21,"onyx")]:
    tin(m,0,0,h,r,k)
for j in range(16):
    a=j*tau/16
    box("onyx",230*cos(a),230*sin(a),73,16,73,60,5,j*22.5)
    box("aqua",240*cos(a),240*sin(a),88,6,48,6,1,j*22.5)
    rod("alloy",(258*cos(a),258*sin(a),1430),(615*cos(a),615*sin(a),1449),12)
for d in (-1,1):
    rod("onyx",(d*223,0,128),(d*223,0,1422),12)
    for h in range(169,1423,148):tin("gilt",d*223,0,h,16,16)
    beam("onyx",(d*613,-682,32),(d*511,-660,1016),129,118)
    for h in (24,536,994):
        box("nickel",d*(620-h*.115),-691,h+26,160,163,52,9)
    for k in (-1,1):
        strand("nickel",[(d*604+k*24,-774,175,17),(d*605+k*24,-789,311,17),(d*571+k*24,-782,473,17),(d*556+k*24,-734,514,17)])
        for h in range(248,448,22):tin("alloy",d*(607-(h-248)*.125)+k*24,-786,h,19,5)
    box("alloy",d*612,-758,104,135,125,184,12)
    for j in range(-2,3):box("aqua",d*612+j*20,-822,107,8,5,108)
    for h in (705,773):
        for j in (-1,1):beam("gilt",(d*537+j*47,-767,h),(d*537,-767,h+43),17,9)
    box("aqua",d*528,-766,902,97,8,12)
    box("alloy",d*313,-645,176,322,39,344,7)
    box("nickel",d*173,-679,144,46,77,287,8)
    box("warm",d*173,-720,151,13,5,180)
box("onyx",0,-670,322,466,93,84,9)
label(0,-720,324,"05",65)
for d in (-1,1):box("aqua",d*137,-718,327,101,6,8)
box("nickel",0,-743,386,513,233,38,12)
for d in (-1,1):
    box("alloy",d*139,-674,141,19,31,281,5)
    box("gilt",d*139,-693,142,7,7,263)
    for j in range(8):
        box("gilt",d*(200+j*31),-669,78,15,6,5,1)
    for j in range(6):
        rod("nickel",(d*162,-724,24+j*45),(d*162,-719,24+j*45),3)
    box("gilt",d*327,-671,238,244,11,9)
    for h in (146,169,192):box("onyx",d*327,-669,h,231,8,13)
    box("alloy",d*253,-710,388,31,224,42,8)
    # Flared outer corner shoes and roof shoulders
    beam("nickel",(d*688,-714,12),(d*583,-714,991),26,42)
    beam("gilt",(d*686,-740,12),(d*582,-740,992),7,8)
    box("alloy",d*373,-676,1433,298,89,58,10)
    box("aqua",d*373,-722,1432,216,5,7)
    box("gilt",d*660,-671,1230,19,32,390)
    for j in range(3):
        box("onyx",d*535,-698,1082+j*121,95,15,15)
        box("gilt",d*535,-707,1082+j*121,69,6,5)
    for j in range(4):
        box("alloy",d*(100+163*j),-708,1568,154,103,54,12)
        box("aqua",d*(100+163*j),-762,1568,103,5,7)
box("gilt",0,-853,375,480,20,15,5)
for x in (-180,0,180):box("warm",x,-783,357,68,19,5)
for h,r,m in [(1477,717,"onyx"),(1510,724,"nickel"),(1530,714,"gilt")]:
    box(m,0,0,h,2*r,2*r,31,10)
lathe("alloy",[(0,0,1545,692,692),(0,0,1631,491,491),(0,0,1644,387,387)],16)
loop("aqua",0,0,1604,551,5)
tin("onyx",0,0,1640,168,33)
for j in range(16):
    a=tau*j/16
    beam("nickel",(679*cos(a),679*sin(a),1553),(479*cos(a),479*sin(a),1635),14,22)
for x in (-99,40,109):
    tin("nickel",x,0,1660,10,107)
    rod("alloy",(x,-33,1765),(x,62,1765),32)
    rod("phosphor",(x,-38,1765),(x,-34,1765),23)
# Hospital bridge, 360 cm span
for h,m in [(480,"alloy"),(504,"nickel"),(823,"onyx")]:
    box(m,-812,-300,h,419,309,27 if h!=504 else 5,2)
for x in (-988,-870,-750,-631):
    for d in (-1,1):
        box("nickel",x,-300+d*139,659,19,21,320,4)
        box("aqua",x,-300+d*127,653,6,4,198,1)
    box("nickel",x,-300,798,27,295,26,5)
    box("warm",x,-300,783,9,170,4)
    box("gilt",x,-300,509,6,231,3)
for d in (-1,1):
    box("phosphor",-810,-300+d*110,509,358,4,3)
    for x in (-981,-631):
        tin("nickel",x,-300+d*123,507,5,109)
for d in (-1,1):
    for h in (545,613):
        rod("gilt",(-999,-300+d*123,h),(-622,-300+d*123,h),4)

# Restraint pistons and paired hoses around the plinth.
for d in (-1,1):
    for k in (-1,1):
        strand("nickel",[(d*234+k*12,-149,11,9),(d*228+k*12,-167,76,9),(d*202+k*12,-148,131,9),(d*192+k*12,-112,157,9)])
    box("onyx",d*226,-151,16,71,83,29,5)
    for j in range(4):
        x=d*231
        tin("nickel",x,0,255+j*304,18,46)
        tin("gilt",x,0,264+j*304,20,11)
    for j in range(5):
        h=197+265*j
        box("onyx",d*519,-688,h,157,28,29,5)
        box("aqua",d*519,-704,h,85,4,6)
    for j in range(2):
        x=d*(270+j*260)
        tin("alloy",x,-947,0,13,66)
        tin("warm",x,-947,66,12,26)
        tin("onyx",x,-947,92,14,6)
def screen(x,y,z,w,mode):
    box("onyx",x,y,z,w,10,w*.54,4)
    box("screen",x,y-6,z,w*.94,3,w*.48)
    label(x,y-9,z+w*.166,["05   /   VESPER","SCAN   /   05","VITAL   /   05"][mode],w*.06,"phosphor")
    for j in range(4):
        box("phosphor",x+w*.30,y-8,z-j*w*.049,w*(.18-j*.024),1,1)
    if mode==2:
        line("aqua",[(x-w*.41+w*.03*j,y-9,z+w*(.08*sin(j*.72)+.04*sin(2*j)-.05)) for j in range(20)],1)
    else:
        if mode==0:
            for q in [[(-.42,0),(-.32,.05),(-.16,.08),(.04,.04),(.14,-.06),(.03,-.04),(-.10,-.12),(-.23,-.08),(-.42,0)],[(-.23,.06),(-.12,.15),(-.18,.05)],[(-.10,.06),(.06,.13),(-.03,.02)],[(-.18,-.03),(-.06,-.02),(-.12,.015),(-.18,-.03)]]:
                line("aqua",[(x+w*u,y-10,z+w*(v-.05)) for u,v in q],1)
        for j in range(10 if mode else 0):
            a=j*.36
            p=x+w*(-.37+j*.049)
            h=z+w*(.08*sin(a)-.05)
            rod("phosphor",(p,y-9,h),(p+w*.049,y-9,h+.026*w*cos(a)),1)
            rod("phosphor",(p,y-9,h+.04*w),(p-.03*w,y-9,h-w*(.09+.04*cos(a))),.9)
    box("gilt",x,y-6,z-w*.26,w*.72,2,2)
def desk(x,y,z,w):
    box("onyx",x,y,z+49,w,80,98,10)
    box("porcelain",x,y,z+57,w+3,82,70,9)
    for h,m in [(12,"gilt"),(79,"aqua"),(97,"nickel")]:box(m,x,y,z+h,w+8,86,6,2)
    for d in (-1,1):
        for j in range(3):
            box("alloy",x+d*w*.35,y-42,z+32+j*16,w*.19,4,14)
            box("nickel",x+d*w*.35,y-45,z+34+j*16,w*.11,3,2)
def terminal(x,y,z):
    tin("alloy",x,y,z,31,11)
    box("onyx",x,y,z+60,38,29,111,6)
    screen(x,y,z+129,73,1)
terminal(311,-788,0)
# Narrow inspection bollards and recessed floor track.
for d in (-1,1):
    box("gilt",d*133,-482,2,4,310,2)
    box("alloy",d*132,-635,4,8,51,5)
for j in range(15):box("onyx",j*15-105,-691,3,8,30,3)

desk(-403,-332,0,260)
for x in (-462,-357):
    tin("nickel",x,-326,100,6,44)
    screen(x,-324,144,92,1)
for d in (-1,1):
    box("nickel",d*434,-852,28,171,96,56,10)
    box("moist",d*434,-852,56,153,85,5)
    for j in range(13):
        x=d*434+59*sin(1.8*j);y=-852+31*cos(j)
        strand("leaf",[(x,y,56,4),(x+j-6,y+3,80,10),(x+2*j-12,y+16,98+j%4*8,.6)],7)
for j in range(7):
    box("slate",(j-3)*176,-812,-2,174,310,8,3)
for d in (-1,1):
    box("gilt",d*143,-801,3,5,299,2)
    box("nickel",360+d*105,-313,135,29,53,269,7)
    box("aqua",360+d*105,-341,142,8,5,182)
box("alloy",360,-313,269,244,59,39,8)
label(360,-344,269,"SCAN",16)
for x in (-497,-376,-255):
    for j in range(3):
        h=63+j*98
        box("nickel",x,545,h,117,101,94,7)
        box("onyx",x,491,h,101,10,77)
        box("honey",x,484,h,76,5,47)
        label(x,479,h,"A-%02d"%(j+int(-x/121)*3),16,"onyx")
# Second floor workbench, articulated overhead carriage, microscope and sample spinner.
for x in (-434,-205,24):
    desk(x,437,500,219)
    screen(x,554,736,191,1 if x<0 else 2)
    for k in (-1,1):
        box("nickel",x+k*42,409,607,70,31,12)
        for j in range(5):
            q=x+k*42+j*12-24
            tin("phosphor",q,409,613,4,24+j%3*4)
            tin("gilt",q,409,637+j%3*4,5,5)
for x in (-402,31):
    box("porcelain",x,449,609,48,38,15,5)
    line("nickel",[(x,449,611),(x,472,649),(x,466,674),(x,433,676)],8)
    for d in (-1,1):
        rod("onyx",(x+d*6,439,674),(x+d*6,421,700),6)
    tin("alloy",x,439,645,9,31)
    box("onyx",x,433,635,38,28,5)
tin("nickel",-203,452,601,35,27)
for j in range(12):
    a=tau*j/12
    tin("aqua",-203+26*cos(a),452+26*sin(a),628,4,31)
box("alloy",-165,434,908,724,76,71,12)
box("aqua",-165,391,910,649,9,11)
for x in (-471,137):tin("nickel",x,436,943,9,38)
arm=[(-311,430,886),(-372,430,787),(-205,430,751),(-205,430,703)]
for a,b in zip(arm,arm[1:]):
    beam("porcelain",a,b,37,34)
    rod("onyx",(a[0],403,a[2]),(a[0],454,a[2]),24)
    rod("gilt",(a[0],397,a[2]),(a[0],402,a[2]),16)
for d in (-1,1):line("alloy",[arm[-1],(-205+d*20,430,689),(-205+d*12,430,668)],5)
# Third floor instrument crescent with chairs facing into the atrium.
g="Gallery"
for j in (-1,0,1):
    x=j*194;y=-371+39*abs(j)
    desk(x,y,1000,176)
    tin("nickel",x,y+10,1100,8,28)
    screen(x,y+10,1145,156,j+1)
    box("onyx",x,y-22,1105,111,24,9)
    for k in range(11):box("phosphor" if k%3 else "amber",x-44+9*k,y-23,1111,6,13,3)
    tin("alloy",x,y-103,1000,31,8)
    tin("nickel",x,y-103,1008,8,39)
    box("dark",x,y-103,1050,66,66,17,8)
    box("alloy",x,y-133,1092,63,15,91,7)
    box("canvas",x,y-123,1094,56,11,81,5)
    for d in (-1,1):line("gilt",[(x+d*33,y-81,1052),(x+d*33,y-81,1076),(x+d*33,y-129,1076)],4)
bake_labels(s)
# Rotate the workstations into the northern observation gallery.
side=s.groups["Gallery"]
side.vertices=[(y,-x,z) for x,y,z in side.vertices]
materials={key:bpy.data.materials.new(key) for key in sorted({k for geo in s.groups.values() for k in geo.slots})}
for name,geo in s.groups.items():
    geo.vertices=[(-x,-y,z) for x,y,z in geo.vertices]
    obj=make_part("SM_"+name,geo,(0,0,0),collection(name),materials,smooth=True)
    export_part(obj,[],out)
bpy.ops.wm.save_as_mainfile(filepath=str(out/"Containment.blend"))
