"""Blender background build. Dimensions in cm, east/north/up relative to each architectural bay."""
from pathlib import Path
import sys
from math import sin, cos, pi, sqrt
from random import Random
import bpy

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "M04/Warehouse"))
from build_station import Station, bake_labels, make_part, export_part, collection

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system = "METRIC"
out = here.parents[1] / "Saved/Sanctuary"
out.mkdir(parents=True, exist_ok=True)
r = Random(904)
s = Station()
g = "Sanctuary"
colors = ["rust", "olive", "bone", "slate", "oxblood", "canvas"]


def box(m,x,y,z,w,d,h,b=0.65,a=0):
    s.box(g,m,(x,y,z),(w,d,h),bevel=b,rot=(0,0,a))


def rod(m,a,b,t,k=10):
    s.cyl(g,m,a,b,t,k)


def tin(m,x,y,z,t,h):
    rod(m,(x,y,z),(x,y,z+h),t,20)


def cable(m,points,t):
    for a,b in zip(points,points[1:]):
        rod(m,a,b,t)



def beam(m,a,b,w,h=None):
    s.beam(g,m,a,b,w,h)


def label(x,y,z,t,h=6,m="bone",side="front"):
    s.text(g,m,t,(x,y,z),h,side)


def loop(m,x,y,z,R,t,count=48):
    cable(m,[(x+R*cos(i*pi*2/count),y+R*sin(i*pi*2/count),z) for i in range(count+1)],t)



from mathutils import Vector as V
from math import tau

def skin(m,pts,faces):
    s.groups[g].append(m,[tuple(p) for p in pts],faces)

def sweep(m,path,n=10,flat=1):
    pts=[V(p[:3]) for p in path]
    vs=[]
    fs=[]
    u=None
    for i,p in enumerate(pts):
        t=(pts[min(i+1,len(pts)-1)]-pts[max(0,i-1)]).normalized()
        if u is None: u=V((1,0,0)) if abs(t.x)<.88 else V((0,1,0))
        v=t.cross(u).normalized()
        u=v.cross(t).normalized()
        for j in range(n):
            a=tau*j/n
            vs.append(p+path[i][3]*(u*cos(a)+flat*v*sin(a)))
            if i:
                h=i*n+j
                k=i*n+(j+1)%n
                fs.append((h-n,k-n,k,h))
    fs.extend([tuple(reversed(range(n))),tuple(range(len(vs)-n,len(vs)))])
    skin(m,vs,fs)

def pinnacle(x,y,z,w,h):
    sweep("slate",[(x,y,z,w),(x,y,z+h*.13,w*.92),(x,y,z+h*.68,w*.25),(x,y,z+h,3)],8)
    for j in range(8):
        a=j*tau/8
        beam("bone",(x+w*cos(a),y+w*sin(a),z),(x,y,z+h),max(4,w*.057))
    for i in range(4):
        t=i*.17+.12
        loop("brass",x,y,z+t*h,w*(1-t)*1.07,max(3,w*.043),8)
    tin("honey",x,y,z+h,5,28)

def lancet(x,y,z,w,h):
    # Recessed twin lights with intersecting pointed ribs.
    for d in (-1,1):
        a=x+d*w*.24
        box("dark",a,y,z+h*.36,w*.47,28,h*.72,1)
        box("amber",a,y-16,z+h*.35,w*.32,8,h*.63,1)
        for i in range(3):
            box("brass",a+(i-1)*w*.11,y-24,z+h*.35,5,7,h*.64)
        for i in range(7):
            box("steel",a,y-25,z+h*(.08+.095*i),w*.4,9,6)
        for q in (-1,1):
            cable("bone",[(a+q*w*.22,y-26,z),(a+q*w*.22,y-26,z+h*.68),(a+q*w*.16,y-26,z+h*.765),(a,y-26,z+h*.82)],8)
        cable("porcelain",[(x+d*w*.53,y-31,z),(x+d*w*.53,y-31,z+h*.7),(x+d*w*.38,y-31,z+h*.85),(x,y-31,z+h)],15)
    loopfront(x,y-35,z+h*.85,w*.103,6)

def loopfront(x,y,z,R,t):
    cable("brass",[(x+R*cos(i*tau/24),y,z+R*sin(i*tau/24)) for i in range(25)],t)

def tower(x,y,z,w,h):
    for i in range(4):
        a=w*(1-i*.086)
        b=z+i*h/4
        box("nickel",x,y,b+h/8,a,a,h/4,24)
        for dz in (0,42,h/4-48):
            box("bone",x,y,b+dz,a+90,a+90,34,5)
        for d in (-1,1):
            for q in (-1,1):
                u=x+d*a*.474
                v=y+q*a*.474
                box("porcelain",u,v,b+h/8,a*.19,a*.19,h/4,14)
                for j in (-1,1):
                    box("bone",u+j*a*.072,v-a*.1,b+h/8,16,22,h/4)
                pinnacle(u,v,b+h/4,a*.128,a*.58)
            lancet(x+d*a*.193,y-a*.5-9,b+103,a*.34,h/4-170)
            for k in range(5):
                box("dark",x+d*(a*.5+7),y+(k-2)*a*.14,b+h*.115,18,a*.091,h*.156)
                box("amber",x+d*(a*.5+18),y+(k-2)*a*.14,b+h*.115,7,a*.041,h*.136)
    pinnacle(x,y,z+h,w*.39,w*1.61)

for d in (-1,1):
    box("concrete",d*2480,4240,1350,601,761,1500,35)
    tower(d*2340,4200,2040,1260,5030)
    for j in range(5):
        x=d*(1950+j*203)
        box("porcelain",x,3850,1720,188,490,737,9)
    for j in range(3):
        x=d*(1560+j*305)
        pinnacle(x,4240,3080,141,825+j*220)
        beam("bone",(d*1820,3940,3150+j*190),(d*2180,3940,3950+j*365),69)
    for x in (3050,3550):
        box("concrete",x*d,4040,1375,390,625,1640,12)
        pinnacle(x*d,4040,2195,241,1200)
        lancet(x*d,3710,1320,270,795)
    for i in range(3):
        x=d*(530+i*314)
        box("concrete",x,4270,3670,310,355,1040,8)
        lancet(x,4080,3230,256,807)
        pinnacle(x,4250,4200,166,910-145*i)
    for i in range(9):
        x=d*(170+i*172)
        pinnacle(x,2890,3225,57,240 if i%3 else 425)
# Open tracery rises behind the bridge and provides a roost for the claws.
for d in (-1,1):
    for j in range(3):
        cable("bone",[(d*(1510-88*j),4030,3130),(d*(1440-88*j),4030,4150),(d*(1120-69*j),4030,4740),(d*580,4030,5150-j*106),(0,4030,5420-j*129)],48)
    for j in range(4):
        x=d*(720+321*j)
        box("porcelain",x,4040,3720,59,79,1230,7)
        pinnacle(x,4040,4335,106,607)
    for j in range(2):
        x=d*(940+350*j)
        beam("bone",(x,4040,4170),(x,3160,4830),92)
        box("steel",x,3180,4730,324,473,143,12)
        box("brass",x,3180,4810,351,482,35)
    for i in range(3):
        x=d*(1682+252*i)
        beam("bone",(x,4030,4350),(x+330*d,4030,5100),49)
for radius in (147,336,376,425):
    loopfront(0,3940,4370,radius,17)
for i in range(16):
    a=tau*i/16
    loopfront(239*sin(a),3940,4370+239*cos(a),82,10)
    beam("bone",(55*sin(a),3940,4370+55*cos(a)),(417*sin(a),3940,4370+417*cos(a)),13)
    rod("honey",(348*sin(a),3900,4370+348*cos(a)),(349*sin(a),3928,4370+349*cos(a)),14)

# Layered chamfered forgings. Extrude a convex elevation along the north axis.
def casing(m,y,depth,outline,lip=6):
    n=len(outline)
    if sum(x*outline[(i+1)%n][1]-z*outline[(i+1)%n][0] for i,(x,z) in enumerate(outline))<0:
        outline=outline[::-1]
    cx=sum(x for x,z in outline)/n
    cz=sum(z for x,z in outline)/n
    pts=[]
    for dy,k in ((-depth/2,.953),(-depth/2+lip,1),(depth/2-lip,1),(depth/2,.953)):
        pts.extend((cx+(x-cx)*k,y+dy,cz+(z-cz)*k) for x,z in outline)
    fs=[tuple(range(n)),tuple(reversed(range(3*n,4*n)))]
    for i in range(3):
        for j in range(n):
            a=i*n+j
            b=i*n+(j+1)%n
            fs.append((a,a+n,b+n,b))
    skin(m,pts,fs)

g="Aegis"
for d in (-1,1):
    def armor(m,y,depth,points):
        casing(m,y,depth,[(x*d,z) for x,z in points],min(10,depth*.24))
    armor("onyx",-9110,490,[(414,5),(1360,5),(1330,787),(1160,1040),(505,1040),(414,931)])
    for q in (-1,1):
        def Y(a):return -9110+q*a
        armor("alloy",Y(270),108,[(423,0),(661,0),(661,933),(548,995),(423,905)])
        armor("nickel",Y(314),162,[(426,822),(1015,822),(1226,907),(1088,1075),(561,1075),(426,957)])
        armor("nickel",Y(286),144,[(690,475),(883,475),(1062,60),(1404,60),(1203,776),(690,776)])
        armor("alloy",Y(277),93,[(664,20),(1040,20),(844,435),(664,435)])
        armor("nickel",Y(350),91,[(734,51),(984,51),(846,375),(734,375)])
        armor("hazard",Y(365),26,[(691,548),(1214,548),(1198,602),(691,602)])
        for j in range(5):
            x=d*(742+j*99)
            box("dark",x,Y(377),788,96,86,92,8)
            box("honey",x,Y(425),788,78,15,51,4)
            box("alloy",x,Y(436),794,83,9,9)
        box("dark",d*593,Y(400),937,233,35,63,9)
        box("signal",d*593,Y(423),939,178,11,21,3)
        for k in range(7):
            box("alloy",d*539,Y(341),75+k*104,176,47,97,9)
            box("gilt",d*541,Y(373),75+k*104,122,20,16,3)
            box("signal",d*455,Y(372),75+k*104,13,8,53)
            for x in (507,579,713,1103):
                rod("steel",(d*x,Y(356),62+k*99),(d*x,Y(380),62+k*99),8,6)
        for x in (644,691):
            rod("nickel",(d*x,Y(377),41),(d*x,Y(377),691),17,22)
            for z in (28,298,643):
                tin("alloy",d*x,Y(377),z,27,49)
        for i in range(5):
            x=d*(830+i*95)
            box("alloy",x,Y(416),1022,8,6,36)
        for x in (415,1275):
            box("steel",d*x,Y(442),83,105,127,164,12)
            box("hazard",d*x,Y(442),145,117,134,26,4)
            box("warm",d*x,Y(516),88,66,22,44,4)
        for j in range(6):
            x=1450+j*417
            armor("concrete",Y(29),190,[(x,0),(x+411,0),(x+411,675),(x,675)])
            box("hazard",d*(x+205),Y(135),406,408,34,75)
            beam("alloy",(d*x,Y(278),0),(d*x,Y(113),714),88,127)
            beam("nickel",(d*x,Y(335),12),(d*x,Y(160),670),49,38)
            box("alloy",d*(x+206),Y(9),693,408,224,43,4)
            for k in range(3):
                box("alloy",d*(x+205),Y(131),147+193*k,389,15,6)
            if j%2==0:
                box("warm",d*x,Y(375),49,64,32,28)
    # Turntable, articulated breech, recoil cylinders, sensor cluster and service rails.
    x=d*1040
    for z,radius,m in [(1030,210,"onyx"),(1084,187,"gilt"),(1136,158,"alloy")]:
        tin(m,x,-9110,z,radius,56)
    box("alloy",x,-9130,1260,322,406,188,32)
    for k in (-1,1):
        rod("nickel",(x+k*71,-9300,1268),(x+k*71,-9740,1332),26,20)
        rod("onyx",(x+k*71,-9350,1276),(x+k*71,-9530,1302),44,20)
        rod("steel",(x+k*71,-9660,1320),(x+k*71,-9760,1334),37,16)
        rod("dark",(x+k*71,-9760,1334),(x+k*71,-9766,1335),26,16)
        box("nickel",x+k*154,-9110,1262,46,351,143,13)
        box("hazard",x+k*179,-9110,1262,9,320,33)
    box("onyx",x,-9174,1388,139,139,66,9)
    box("frost",x,-9246,1387,97,8,21)
    for q in (-1,1):
        for z in (1120,1181):box("brass",d*842,-9110+q*197,z,689,7,7)
        for i in range(7):tin("brass",d*(507+i*112),-9110+q*197,1075,4,108)
    for i in range(3):
        tin("steel",d*(527+i*61),-9020,1071,11,554-i*73)
        tin("signal",d*(527+i*61),-9020,1625-i*73,9,14)
    for i in range(13):
        box("hazard",d*322,-9890+i*110,6,9,92,2)
        if i%3==0:box("warm",d*356,-9890+i*110,7,11,47,3)

g="Cloister"
# Archivolts over the central rose, rib mouldings and finials.
for d in (-1,1):
    for j in range(5):
        x=d*(1920-j*95)
        cable("gilt" if j in (1,4) else "nickel",[(x,3580,3300),(x,3580,4050),(x*.89,3580,4650),(x*.61,3580,5090),(0,3580,5790-j*139)],44 if j%2==0 else 18)
    for i in range(4):
        z=2040+i*1257
        a=1260*(1-i*.086)
        for k in (-1,1):
            x=d*2340+k*a*.48
            y=4200-a*.62
            sweep("alloy",[(x,y,z,86),(x,y,z+110,86),(x,y,z+153,54),(x,y,z+996,45),(x,y,z+1085,78),(x,y,z+1250,81)],18)
            for j in range(5):
                tin("gilt",x,y,z+33+j*274,79,14)
            for q in (-1,1):tin("nickel",x+q*78,y,z,18,1171)
            tin("warm",x,y-56,z+213,9,644)
        for j in range(10):
            x=d*2340+(j-4.5)*a*.089
            box("alloy",x,4165-a*.5,z+43,a*.077,165,86,7)
            box("gilt",x,4073-a*.5,z+43,a*.044,28,17)
    # Paired aisle towers and curved flying buttresses.
    x=d*3380
    tower(x,3870,2170,673,2300)
    for i in range(3):
        z=2920+i*596
        for y in (3370,4320):
            for j in range(3):
                cable("gilt" if j==1 else "nickel",[(d*3400,y,z+89*j),(d*3130,y,z+94+89*j),(d*2810,y,z+407+89*j),(d*2550,y,z+960+89*j)],39)
    for z in (1740,2270):
        for j in range(2):
            cable("alloy",[(d*3080,3399,z+j*108),(d*3080,3190,z+j*108),(d*2980,3060,z+j*108),(d*2740,3010,z+j*108),(d*2490,3010,z+j*108)],37)
    for j in range(5):
        x=d*(1220+122*j)
        beam("nickel",(x,2835,3050),(x,2835,3400+j*112),49)
        pinnacle(x,2835,3400+j*112,59,290)
    for i in range(9):
        x=d*(697+125*i)
        box("gilt",x,2858,2418,104,185,21,4)
    for i in range(7):
        x=d*(560+193*i)
        box("alloy",x,2927,3057,181,274,98,13)
        box("warm",x,2780,3053,124,14,8)
    # Lantern piers along each of the six field edges leave the cross paths open.
    for n in (-1150,-3350,-5550):
        for j in range(5):
            x=d*479
            y=n-575+j*294
            sweep("alloy",[(x,y,5,25),(x,y,42,24),(x,y,51,15),(x,y,83,15),(x,y,94,21)],12)
            tin("honey",x,y,94,16,19)
            tin("nickel",x,y,113,21,6)
            for q in (-1,1):
                box("gilt",x+q*17,y,104,5,6,23)
            if j<4:
                for z in (49,75):rod("brass",(x,y,z),(x,y+294,z),3,8)
    # Service corridor on perimeter walls.
    for j in range(16):
        y=-8270+j*819
        x=3930*d
        box("alloy",x,y,512,77,792,45,6)
        for z in (553,611):rod("gilt",(x,y-410,z),(x,y+410,z),4)
        for k in range(5):tin("alloy",x,y-407+k*164,526,6,89)
        if j%2==0:
            box("nickel",x,y,394,89,106,297,8)
            box("honey",x-d*49,y,391,8,29,108)
for k in range(24):
    a=k*tau/24
    loopfront(492*cos(a),3910,4370+492*sin(a),53,7)

g="Dormer"
# Roof ridge ventilator, projecting bay windows and laminated interior ceiling ribs.
for d in (-1,1):
    for y in (-310,310):
        beam("gilt",(d*417,y,958),(0,y,1264),21)
        beam("nickel",(d*396,y,261),(d*293,y,343),15)
    for j in range(5):
        y=-250+j*125
        x=d*407
        box("alloy",x,y,626,67,118,65,8)
        box("gilt",x+d*36,y,637,11,91,11)
        box("nickel",x,y,909,65,119,71,8)
        for k in (-1,1):
            tin("alloy",x,y+k*58,635,9,291)
        box("warm",x+d*28,y,877,6,81,7)
    for y in (-365,-184,0,184,365):
        cable("gilt",[(d*377,y,249),(d*331,y,293),(d*290,y,322),(d*244,y,334),(d*156,y,334)],5)
    for i in range(3):
        x=d*(181+i*71)
        box("alloy",x,-531,344,68,54,41,4)
        box("honey",x,-562,345,44,9,7)
for y in (-304,304):
    tin("alloy",0,y,1222,55,98)
    for z in range(1265,1356,20):tin("nickel",0,y,z,66,8)
g="Aqueduct"
for d in (-1,1):
    for y in range(-1740,1800,495):
        cable("alloy",[(d*384*cos(tau*j/48),y,263+384*sin(tau*j/48)) for j in range(13)],12)
        tin("nickel",d*384,y,10,15,258)
        for z in (76,234):tin("gilt",d*384,y,z,18,20)
        box("alloy",d*206,y,432,66,86,17,4)
        box("warm",d*206,y,421,53,62,7)
        for q in (-1,1):rod("steel",(d*206+q*25,y,438),(d*206+q*25,y,542),3)
    for y in (-1850,1850):
        box("alloy",d*232,y,139,84,41,226,9)
        for j in range(7):box("nickel",d*232,y,70+22*j,62,47,9)
        box("frost",d*232,y,225,51,46,9)
g="Foundry"
for d in (-1,1):
    for j in range(3):
        x=d*(405+j*123)
        box("alloy",x,-1012,268,101,67,83,9)
        for k in range(4):box("gilt",x,-1050,241+16*k,72,11,6)
    for y in (-720,-353,341,704):
        beam("nickel",(d*715,y,341),(d*433,y,501),38)
        box("alloy",d*486,y,462,106,86,35,6)
        box("warm",d*486,y,440,83,59,7)
    for z in (368,407):rod("gilt",(d*678,-830,z),(d*678,830,z),12)
    for j in range(3):
        x=d*(490+j*86)
        sweep("alloy",[(x,211,596,39),(x,211,811,39),(x,211,838,29),(x,211,1142-j*62,29)],20)
        for k in range(3):tin("nickel",x,211,974-j*62+24*k,34,9)
g="Botany"
for d in (-1,1):
    for j in range(3):
        x=-481+j*259
        box("nickel",x,d*404,331,238,85,79,12)
        box("gilt",x,d*452,329,167,13,11)
        box("warm",x,d*355,297,125,22,8)
    for y in (-280,-55,174):
        beam("alloy",(d*371,y,248),(d*300,y,304),14)
for z in (271,291): rod("nickel",(-565,0,z),(-565,306,z),6)
g="Atlas"
for d in (-1,1):
    for i in range(6):
        y=144+i*192
        cable("alloy",[(d*1686,y,293),(d*1620,y,356),(d*1509,y,420),(d*1300,y,446)],29)
        cable("gilt",[(d*1653,y,287),(d*1599,y,336),(d*1497,y,390),(d*1300,y,415)],5)
    for j in range(5):
        x=d*(321+182*j)
        box("alloy",x,1460,334,169,81,78,8)
        box("amber",x,1415,318,136,8,9)
        for k in range(6):box("nickel",x-55+k*22,1413,351,11,9,23)

g="Aegis"
for d in (-1,1):
    for q in (-1,1):
        y=-9110+q*368
        for j in range(4):
            x=d*(721+j*115)
            box("alloy",x,y,664,4,14,188,1)
            for z in (617,711):
                rod("steel",(x+d*25,y,z),(x+d*25,y+q*17,z),7,6)
        for i in range(3):
            x=d*(684+i*142)
            box("alloy",x,-9110+q*401,899,4,14,116)
            box("onyx",x,-9110+q*404,1027,81,18,23,3)
            box("nickel",x,-9110+q*419,1027,61,26,9,2)
        for i in range(4):
            x=d*(859+i*43)
            beam("alloy",(x,y,478),(x+146*d,y,146),6)
        for j in range(6):
            x=d*(1660+j*417)
            box("onyx",x,-9110+q*133,68,342,55,118,7)
            box("alloy",x,-9110+q*169,85,326,47,66,8)
            for i in range(8):
                box("steel",x+(i-3.5)*35,-9110+q*196,86,14,12,43,2)
            for k in (-1,1):
                box("nickel",x+k*123,-9110+q*152,561,121,45,176,8)
                for z in (488,626):
                    rod("steel",(x+k*123,-9110+q*176,z),(x+k*123,-9110+q*189,z),9,6)
            box("alloy",x,-9110+q*148,575,91,56,47)
            box("warm",x,-9110+q*178,573,59,8,12)
    for z in (320,666):
        for j in range(5):
            box("alloy",d*406,-9260+j*77,z,33,65,77,8)
            box("gilt",d*385,-9260+j*77,z,13,58,17)
g="Cloister"
# Water hall manifold and gauge guards.
for d in (-1,1):
    x=2570+d*381
    loopfront(x,2874,213,54,6)
    for k in range(8):
        a=k*pi/4
        rod("nickel",(x+54*sin(a),2874,213+54*cos(a)),(x+54*sin(a),2862,213+54*cos(a)),4,6)
    for j in range(3):
        y=3160+j*508
        cable("nickel",[(2570+d*693,y,272),(2570+d*693,y,397),(2570+d*611,y,476),(2570+d*497,y,514),(2570+d*193,y,514)],13)
        box("alloy",2570+d*390,y,498,125,57,26,6)
        box("warm",2570+d*390,y,480,106,29,7)
    for j in range(4):
        x=-1160+d*409
        y=768+j*112
        box("alloy",x,y,12,42,104,12,3)
        box("gilt",x,y,19,24,73,4)
    for j in range(3):
        x=-620+d*(302+j*155)
        box("alloy",x,3080,477,132,162,84,12)
        for k in range(4):box("nickel",x,3080,432,111,7,14,1,k*45)
        tin("warm",x,3080,423,24,8)
# Segmented architraves at the public entrance.
for d in (-1,1):
    for k in range(3):
        x=-620+d*(244+k*29)
        cable("gilt" if k==1 else "alloy",[(x,2716,19),(x,2716,227),(x-45*d,2716,294),(x-103*d,2716,333),(x-167*d,2716,351)],10)


g="EmberWyrm"
# Catmull-Rom coils, dimensional scale plates and swept dorsal spines.
def spline(knots,k=6):
    arr=[V(p) for p in [knots[0],*knots,knots[-1]]]
    result=[]
    for i in range(1,len(arr)-2):
        a,b,c,d=arr[i-1:i+3]
        for j in range(k):
            t=j/k
            result.append(tuple(.5*(2*b+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t**3)))
    return result+[knots[-1]]

body=spline([(3550,3340,2010,9),(4120,3600,3020,115),(3350,4140,3900,224),(500,4960,3310,285),(-3120,4920,2970,350),(-4090,3910,4230,401),(-3390,3390,4970,456),(-1240,4370,5520,609),(0,4840,6220,1050),(320,4580,7200,765),(595,4280,8240,625),(460,4030,9290,512),(-65,3640,9690,547),(-483,3040,9610,501)],8)
sweep("crimson",body,48)
for i in range(3,len(body)-2,1):
    p=V(body[i][:3])
    t=(V(body[i+1][:3])-V(body[i-1][:3])).normalized()
    u=t.cross(V((0,-1,0))).normalized()
    v=u.cross(t).normalized()
    R=body[i][3]
    for j in range(-13,13):
        a=(j+(i%4)*.25)*tau/26
        N=v*cos(a)+u*sin(a)
        B=t.cross(N)
        base=p+N*R*1.016
        w=R*.14
        h=max(R*.22,(V(body[i+1][:3])-V(body[i-1][:3])).length*.61)
        vs=[base+t*h,base+B*w,base-t*h*1.46+N*w*.56,base-B*w,base+N*w*.55,base-N*w]
        mat="ivory" if i>58 and abs(j)<=4 else ("scarlet" if (j+i)%3 else "crimson")
        skin(mat,vs,[((k+1)%4,k,4) for k in range(4)]+[(k,(k+1)%4,5) for k in range(4)])
    if i>10 and i%3==0:
        for sign in (-1,1):
            a=sign*1.09
            D=u*sin(a)+v*cos(a)
            A=t.cross(D)
            base=p+D*R*1.067
            sweep("frost",[(*(base+t*R*.23),2),(*base,R*.041),(*(base-t*R*.21+D*R*.055),R*.018),(*(base-t*R*.34),1)],9)
            if i%6==0:
                for j in range(3):
                    q=base+A*(j-1)*R*.06
                    sweep("glacier" if j==1 else "frost",[(*q,R*.026),(*(q+D*R*.14-t*R*.09),R*.039),(*(q+D*R*.23-t*R*.235+A*R*.073),R*.019),(*(q+D*R*(.32+j*.067)-t*R*.33),1)],8)
    if i%3==0:
        for side in (-1,1):
            axis=u*side*.94+v*.35
            sweep("frost",[(*(p+axis*R*.98),R*.055),(*(p+axis*R*1.14-t*R*.17),R*.035),(*(p+axis*R*1.31-t*R*.53),1)],8)
    for q in (-1,1):
        N=u*q*.7-v*.72
        sweep("horn",[(*p,R*.2),(*(p+N*R),R*.18),(*(p+N*R*1.54-t*R*.61),3)])
# Wings, ribs fan from the wrist. Scalloped, cambered, closed membranes.
for d in (-1,1):
    def mirror(p):return (p[0]*d,p[1],p[2])
    def bone(m,pts):
        sweep(m,spline([(*mirror(p),p[3]) for p in pts],4),12)
    bone("crimson",[(480,4850,6580,524),(2240,5580,7410,331),(4220,4960,9650,220),(5300,4190,10120,145),(7080,3800,9840,87),(9100,3560,8260,4)])
    bone("horn",[(4220,4960,9650,197),(4690,4380,10300,116),(4820,3950,10750,4)])
    tips=[(9100,3560,8260),(10300,3600,5240),(8480,4120,4040),(6540,4780,3550),(4880,5520,3340),(2850,5770,3920),(510,5340,5630)]
    def rib(j,t):
        tip=V(mirror(tips[j]))
        wrist=V(mirror((4220,4960,9650)))
        if j==0:
            cur=spline([(4220,4960,9650,1),(5300,4190,10120,1),(7080,3800,9840,1),(9100,3560,8260,1)],6)
            return V(mirror(cur[round(t*18)]))
        if j==6:
            cur=spline([(4220,4960,9650,1),(2240,5580,7410,1),(480,4850,6580,1),(510,5340,5630,1)],6)
            return V(mirror(cur[round(t*18)]))
        return wrist.lerp(tip,t)+V((d*(6-j)*232,310,612))*sin(t*pi)
    for j in range(6):
        if j:
            sweep("crimson",[(*rib(j,i/18),132-6.9*i) for i in range(19)])
        vs=[]
        fs=[]
        for i in range(19):
            t=i/18
            for k in range(11):
                a=k/10
                p=rib(j,t).lerp(rib(j+1,t),a)
                p+=V((-d*240,410,536))*sin(a*pi)*t**1.5
                p.y+=(sin(a*5*pi)*64+sin(a*11*pi+t*3)*22)*t
                if i==18:
                    p.z+=(-181 if k%2 else 48)*sin(a*pi)*(1+.5*sin(j*3+k))
                    p.x+=d*(103 if k%2 else -48)*sin(a*pi)
                vs.append(p)
                h=i*11+k
                if i and k:
                    if i>1:fs.append((h-12,h-11,h-1))
                    fs.append((h-1,h-11,h))
        for col in (2,5,8):
            veins=[(*vs[row*11+col],5+17*(1-row/18)) for row in range(3,19)]
            sweep("crimson",veins,6)
        if j:
            for i in range(2,15):
                p=rib(j,i/18)
                sweep("scarlet",[(*p,129-i*6),(*(p+V((d*65,-89,-78))),64-i*3),(*(p+V((d*172,-110,-219))),2)],6)
        skin("wing",vs,fs)
        skin("wing",[p+V((0,6,0)) for p in vs],[f[::-1] for f in fs])
    for i in range(9):
        p=rib(0,i/18)
        sweep("scarlet",[(*p,155-i*7),(*(p+V((d*141,-51,195))),69),(*(p+V((d*278,-125,360-19*i))),2)],8)
    bone("crimson",[(541,4410,6760,351),(1090,3720,6080,283),(822,3110,5570,197),(927,3000,5320,254)])
    for k in (-1,0,1):
        x=942+k*173
        bone("scarlet",[(934,3040,5350,127),(x,2810,5180,103),(x,2710,4990,63)])
        bone("horn",[(x,2710,4990,79),(x-36,2690,4860,48),(x-87,2720,4740,2)])


# Head local axis points along the muzzle, turned towards the western approach.
def H(x,y,z):
    return (-460+.835*x-.55*y,3080-.55*x-.835*y,9590+z-.32*y)
def horn(m,pts,flat=1):
    sweep(m,spline([(*H(*p[:3]),p[3]) for p in pts],4),24,flat)
horn("crimson",[(0,-453,-67,281),(0,0,71,558),(0,411,98,502),(0,848,33,308),(0,1271,35,266),(0,1451,32,129)],.78)
horn("ivory",[(0,12,-239,374),(0,432,-337,354),(0,882,-426,246),(0,1242,-398,182),(0,1372,-345,62)],.45)
horn("oxblood",[(0,354,-211,327),(0,651,-215,243),(0,1126,-240,125)],.39)
for d in (-1,1):
    def side(m,pts,flat=1):
        horn(m,[(x*d,y,z,w) for x,y,z,w in pts],flat)
    side("horn",[(297,41,302,213),(582,-441,596,151),(760,-1068,829,93),(977,-1350,1390,72),(960,-1120,1920,2)])
    side("scarlet",[(275,83,299,193),(481,-271,519,146),(615,-579,686,3)])
    side("dark",[(409,391,142,127),(411,566,151,119),(358,741,148,38)])
    side("glacier",[(505,405,185,14),(535,531,137,89),(428,695,127,5)],.7)
    side("dark",[(560,523,84,9),(563,533,134,14),(554,547,178,6)])
    side("scarlet",[(307,834,150,49),(495,509,246,116),(611,42,331,104),(927,-547,494,2)])
    side("horn",[(172,1160,125,55),(203,1293,184,55),(188,1385,123,23)])
    for j in range(5):
        z=170-j*135
        side("scarlet" if j%2 else "crimson",[(344,332,z,143),(571,-52,z,131),(779,-590,z+111,87),(977,-990,z+354-j*84,3)])
    for j in range(8):
        x=312-14*j
        y=610+108*j
        size=269 if j in (1,6) else 135
        side("ivory",[(x,y,-65,54),(x,y+39,-147,43),(x-9,y+24,-83-size,2)])
        side("ivory",[(x-33,y,-372,38),(x-32,y+42,-261,3)])
    side("horn",[(251,376,-386,101),(336,301,-671,68),(353,94,-1021,2)])
for j in range(4):
    horn("scarlet",[(0,810-j*255,216+j*47,112),(0,666-j*265,347+j*68,66),(0,466-j*330,417+j*117,2)])

for d in (-1,1):
    for j in range(4):
        horn("scarlet",[(d*290,-105-j*134,240-j*76,155),(d*(520+j*42),-573-j*112,291-j*106,106),(d*(986+j*46),-1130-j*105,666-j*115,2)])
    horn("horn",[(d*396,19,357,135),(d*780,-395,765,103),(d*1320,-843,1210,2)])
    horn("ivory",[(d*176,1155,14,28),(d*540,1380,128,19),(d*896,1260,79,13),(d*1200,820,-160,8),(d*1340,611,6,2)])
    for i in range(6):
        horn("ivory",[(d*(231+i*23),1100-i*114,-90,61),(d*(249+i*24),1061-i*114,-152,45),(d*(254+i*24),1051-i*114,-209,3)])
    for i in range(10):
        x=d*(61+i*25)
        horn("scarlet",[(x,990-i*89,192+i*20,69),(x+d*52,878-i*87,278+i*24,54),(x+d*100,751-i*87,311+i*24,2)])

# Swept, tapering mane strands and bony brow ridges.
mane=Random(413)
for d in (-1,1):
    for j in range(55):
        x=mane.uniform(210,520)
        y=mane.uniform(-503,195)
        z=mane.uniform(-335,401)
        length=mane.uniform(1240,2560)
        wave=mane.uniform(0,tau)
        pts=[]
        for k in range(15):
            t=k/14
            pts.append((d*(x+735*t+127*sin(t*7+wave)),y-length*t,z+232*sin(t*8+wave)*t+90*t-430*t*t,1+(1-t)**1.34*(43+j%6*10)))
        horn("ivory" if j%6==0 else "mane",pts,.55)
    for j in range(8):
        x=331+j*29
        horn("horn",[(d*x,401-j*74,311,98),(d*(x+175),164-j*94,482+j*22,58),(d*(x+407),-103-j*126,591+j*55,1)])
    for j in range(7):
        horn("scarlet",[(d*(345-j*20),659+j*94,106,64),(d*(403-j*22),574+j*91,169,48),(d*(448-j*19),519+j*90,230,1)])
    horn("glacier",[(d*433,686,156,7),(d*541,499,153,24),(d*562,291,198,4)])
    horn("horn",[(d*155,1421,-64,58),(d*178,1470,-159,34),(d*143,1480,-288,1)])



# Repeating 4 m curtain segment. Keep towers separate to instance long runs.
g="Curtain"
box("slate",0,0,828,400,104,1660,3)
for z,w,h,m in [(87,173,182,"alloy"),(207,157,47,"nickel"),(1220,135,54,"alloy"),(1261,148,15,"gilt"),(1550,159,57,"nickel"),(1600,182,49,"alloy")]:
    box(m,0,0,z,400,w,h,3)
for d in (-1,1):
    for i in (-1,1):
        x=i*99
        box("concrete_dark",x,d*52,719,189,22,937,5)
        box("onyx",x,d*59,1397,177,26,215,6)
        for j in (-1,1):
            box("nickel",x+j*67,d*74,1398,15,29,217,2)
            beam("gilt",(x+j*65,d*86,1441),(x,d*86,1500),9)
        box("amber",x,d*73,1383,16,5,113)
        box("alloy",x,0,1710,110,106,158,8)
        box("gilt",x,0,1792,115,111,12)
    beam("alloy",(0,d*114,0),(0,d*57,1211),52,58)
    box("honey",0,d*151,131,14,8,107)
g="Watch"
for z,w,h,m in [(0,270,246,"alloy"),(216,232,1775,"slate"),(1910,254,110,"nickel"),(2010,277,40,"gilt"),(2046,263,265,"onyx"),(2312,288,69,"alloy")]:
    box(m,0,0,z+h/2,w*2,w*2,h,13)
for k in range(4):
    a=k*pi/2
    def at(x,y,z):return (x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),z)
    for j in range(-2,3):
        x=j*103
        box("amber",*at(x,-264,2176),56,10,168,3,k*90)
        box("nickel",*at(x+48,-269,2178),23,32,251,3,k*90)
        box("alloy",*at(x,-241,2440),63,80,148,6,k*90)
        if abs(j)<2:
            beam("onyx",at(x,-247,230),at(x,-234,1900),71,39)
            beam("gilt",at(x,-271,336),at(x,-258,1841),7)
    beam("nickel",at(216,-295,0),at(216,-223,1955),92,93)
    pinnacle(*at(230,-230,2376),58,282)
    for z in (262,1780,1870):box("gilt",*at(0,-260,z),455,23,13,2,k*90)
# Entry pointed rib, outside the passage.
g="Crown"
for d in (-1,1):
    for i in range(4):
        cable("gilt" if i==1 else "alloy",[(d*410,-i*31,1020),(d*410,-i*31,1250),(d*330,-i*31,1480),(d*176,-i*31,1640),(0,-i*31,1750)],28)
    for i in range(7):
        x=45+i*59
        z=1760-i*49-i*i*3
        box("slate",d*x,0,(1960+z)/2,61,153,1960-z,2)
        box("nickel",d*x,-82,(1960+z)/2,13,25,1960-z)
box("alloy",0,0,1983,951,222,72,8)
box("gilt",0,-116,1977,906,16,13)
for j in range(-4,5):box("nickel",j*101,0,2084,57,132,133,6)
# Central support: dark carved channels and metallic fluting.
g="Regalia"
for d in (-1,1):
    for j in (-1,0,1):
        x=d*1580+j*233
        beam("onyx",(x,2812,210),(x-d*642,2812,2320),54 if j else 102,64)
        beam("gilt",(x,2777,210),(x-d*642,2777,2320),11,11)
    for i in range(8):
        x=d*(1550-i*80)
        s.box(g,"nickel",(x,2765,309+i*263),(151,51,41),bevel=6,rot=(0,-17*d,0))
        rod("honey",(x,2732,309+i*263),(x,2742,309+i*263),11,8)
# Each occupied building has a different skyline and instrument bay.
for g,title,h in [("Relay","01  /  SIGNAL",1750),("Hab","02  /  HABITAT",1040),("Medic","03  /  MEDICAL",1320),("Works","05  /  FOUNDRY",1610)]:
    base=737 if g=="Works" else 525
    box("alloy",0,0,base,866,930,98,18)
    if g=="Medic":
        # A drum of ceramic shielding, observation ribbon and rooftop oxygen plant.
        sweep("porcelain",[(0,0,560,369),(0,0,675,455),(0,0,1120,455),(0,0,h,346)],32)
        for z in (677,940):
            tin("onyx",0,0,z,461,169)
            for j in range(32):
                angle=j*tau/32
                x,y=cos(angle),sin(angle)
                box("frost",462*x,462*y,z+86,9,81,106,2,j*360/32)
                tin("nickel",461*cos(angle+pi/32),461*sin(angle+pi/32),z,9,170)
            loop("glacier",0,0,z+8,461,5,32)
        for z in (644,864,1120):tin("nickel",0,0,z,476,21)
        box("onyx",-467,0,900,52,267,353,13)
        for k in (0,1):box("glacier",-495,0,900,9,186 if k else 43,43 if k else 186)
        tin("alloy",0,0,h,365,54)
    else:
        box("onyx",0,0,(base+h)/2,731,782,h-base,32)
        for d in (-1,1):
            for i in range(-2,3):
                y=i*143
                box("nickel",d*373,y,(base+h)/2,69,124,h-base-47,9)
                box("dark",d*412,y,(base+h)/2,21,95,h-base-109,6)
                for j in range((h-base-125)//86):
                    box("amber",d*425,y,base+115+j*86,8,75,42,1)
            for q in (-1,1):
                beam("alloy",(d*423,q*413,base),(d*342,q*383,h),62,66)
                beam("gilt",(d*423,q*451,base),(d*342,q*421,h),9)
            for x in (-215,0,215):box("nickel",x,d*391,(base+h)/2,181,61,h-base-80,13)
        box("alloy",0,0,h,831,891,79,17)
        box("gilt",0,0,h+43,798,845,11)
    box("onyx",0,-467,base,555,33,80,7)
    label(0,-487,base,title,35,"honey")
    if g=="Medic":
        box("onyx",0,-467,h-345,381,65,381,14)
        for k in (0,1):box("glacier",0,-506,h-345,329 if k else 84,22,84 if k else 329)
        for d in (-1,1):
            tin("porcelain",d*193,0,h+42,152,214)
            loop("glacier",d*193,0,h+211,153,9)
    elif g=="Relay":
        for i in range(3):
            y=(i-1)*234
            tin("alloy",0,y,h,91,164)
            tin("nickel",0,y,h+150,17,530-135*i)
            tin("signal",0,y,h+680-135*i,14,27)
            for j in range(3):loop("gilt",0,y,h+130+j*54,103-j*16,7)
        lancet(0,-456,base+89,411,1000)
    elif g=="Works":
        for i in range(3):
            x=(i-1)*235
            tin("alloy",x,112,h,97,596-i*122)
            for j in range(4):tin("gilt" if j==2 else "nickel",x,112,h+410-i*122+j*53,111,24)
            for j in range(9):box("hazard",x,-440,base+138+j*75,168,47,28)
    else:
        for d in (-1,1):
            s.box(g,"slate",(d*207,0,h+151),(487,886,38),bevel=6,rot=(0,d*27,0))
            for y in range(-392,393,112):beam("gilt",(d*422,y,h+67),(0,y,h+278),11)
        for i in (-1,0,1):lancet(i*210,-424,base+60,173,391)
    if g=="Relay":
        # Tilted parabolic receiver, concentric wire ribs, three struts to feed.
        def dish(i,t):
            r=i*44
            b=r*r/705
            return (-482-b*.8+r*.6*cos(t),r*sin(t),1550+b*.6+r*.8*cos(t))
        rod("nickel",(-348,0,1350),dish(0,0),52)
        for i in range(1,8):
            cable("gilt" if i==7 else "alloy",[dish(i,tau*j/36) for j in range(37)],7)
        for j in range(24):
            t=j*tau/24
            cable("nickel",[dish(i,t) for i in range(8)],5)
            if j%8==0:rod("brass",dish(7,t),(-770,0,1766),7)
        rod("onyx",(-770,0,1766),(-821,0,1804),32)
        for d in (-1,1):
            beam("alloy",(-525,d*372,517),(-438,d*343,1695),83)
            beam("gilt",(-570,d*372,517),(-483,d*343,1695),11)
            for z in (620,992,1310):box("nickel",-462,d*370,z,177,144,57,11)
            for y in (-58,93):
                for q in (-1,1):
                    box("nickel",d*321+q*48,y+55,88,8,9,60)
                    box("alloy",d*249,y+q*54,74,10,11,96)
                box("alloy",d*313,y,76,139,126,9,3)
                box("onyx",d*321,y,118,138,142,10,4)
                box("phosphor",d*321,y-69,121,110,6,3)
                box("alloy",d*250,y,96,8,124,48,3)
                for j in range(5):box("honey",d*244,y-38+j*16,98,4,7,20,1)
    if g=="Hab":
        box("alloy",-531,0,570,256,858,42,9)
        for y in range(-393,394,131):
            beam("nickel",(-435,y,368),(-644,y,552),14)
            tin("brass",-634,y,582,5,143)
            box("bone",-563,y,622,104,113,58,6)
            for j in range(9):
                x=-563+31*sin(j*4)
                v=y+38*cos(j*5)
                rod("olive",(x,v,642),(x+13*cos(j),v+15*sin(j),679+j*6),11,6)
        for z in (656,717):rod("gilt",(-634,-398,z),(-634,398,z),5)
        box("alloy",0,342,98,259,88,10,3)
        for i in range(5):
            x=-105+i*52
            tin("alloy",x,331,102,18,11)
            tin("frost",x,331,113,15,43)
            tin("nickel",x,331,156,17,7)
            loop("phosphor",x,331,146,15,2,12)
    if g=="Works":
        for i in (-1,1):
            y=i*203
            tin("alloy",516,y,620,108,792)
            for z in range(680,1400,152):
                tin("nickel",516,y,z,115,33)
                tin("hazard",516,y,z+34,112,14)
            cable("gilt",[(516,y,1400),(516,y,1490),(436,y,1550),(353,y,1550)],29)
            for j in range(4):tin("steel",627,y-60+j*40,667,10,668)
    if g=="Medic":
        for d in (-1,1):
            x=d*309
            for y in (4,117):
                cable("porcelain",[(x+v,y,z) for v,z in [(-83,53),(-83,143),(-54,185),(54,185),(83,143),(83,53)]],9)
                box("phosphor",x,y,175,99,8,4)
            box("alloy",x,60,195,92,167,18,6)
            box("screen",x,-28,194,82,9,48,3)
            cable("phosphor",[(x+v,-35,194+z) for v,z in [(-37,0),(-18,0),(-12,9),(-8,-10),(0,16),(5,0),(37,0)]],1.4)
            for k in (-1,1):
                box("alloy",x+k*70,60,47,42,185,18,3)
                box("nickel",x+k*73,60,27,29,158,33,4)
                box("frost",x+k*88,60,46,6,143,6)
            box("alloy",x,60,15,180,194,19,5)
    if g!="Works":
        # Inset workstation at the rear, clear of the entrance and centre aisle.
        for i in range(-1,2):
            x=i*76
            box("onyx",x,366,224,75,13,75,4)
            box("screen",x,357,224,67,6,64,2)
            for j in range(9):
                v=8+int(29*(.5+.5*sin(j*1.6+i)))
                box("glacier" if g=="Medic" else "honey",x+j*6-24,353,203+v/2,3,2,v)
        for d in (-1,1):
            cable("nickel",[(d*139,387,120),(d*139,387,263),(d*106,387,290),(0,387,290)],7)
        label(0,350,278,title,11,"bone")
bake_labels(s)
materials={key:bpy.data.materials.new(key) for key in sorted({k for geo in s.groups.values() for k in geo.slots})}
for name,geo in s.groups.items():
    geo.vertices=[(y,-x,z) for x,y,z in geo.vertices]
    obj=make_part("SM_"+name,geo,(0,0,0),collection(name),materials,smooth=True)
    export_part(obj,[],out)
bpy.ops.wm.save_as_mainfile(filepath=str(out/"Sanctuary.blend"))
