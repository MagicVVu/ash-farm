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
out = here.parents[1] / "Saved/Bastion"
out.mkdir(parents=True, exist_ok=True)
r = Random(904)
s = Station()
g = "Relief"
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


# Relief coordinates read left to right from the north side, facing south.
box("dark",0,0,44,485,271,85,12)
box("steel",0,0,83,548,322,30,9)
box("estuary",0,0,98,522,296,3)
for d in (-1,1):
    box("zinc",d*266,0,98,11,296,7,2)
    box("steel",0,d*153,98,533,10,7)
    for i in range(-3,4):
        x=i*68
        box("painted",x,d*137,40,65,8,59,3)
        box("dark",x,d*142,56,24,4,6)
        box("brass",x,d*145,56,15,2,3)
        for j in range(4):
            box("dark",x,d*142,20+j*5,43,2,2,0)
    for e in (-1,1):
        box("dark",e*214,d*160,82,62,6,17,2)
        box("signal",e*214,d*164,85,48,2,3)
        box("brass",e*244,d*151,99,21,17,6)
    for i in range(-22,23):
        box("bone",i*10,d*151,102,1,6 if i%5==0 else 3,.4,0)
label(0,162,83,"NY    /    SECTOR  04     +     RELAY   GRID",6,"bone","back")

def plot(x,y,w,d,h,z=100,m="model"):
    box(m,-x,y,z+h/2,w,d,h,0)


def coast(y):
    return -158+.28*(y+110)+.004*(y+35)**2,238-.002*(y+45)**2


# Stepped waterfront, alleys, six bands of city blocks and financial skyline.
for i in range(30):
    y=-135+i*8
    a,b=coast(y)
    plot((a+b)/2,y,b-a,8.15,1.4,99.5,"slate")
    plot(a,y,2,8,1,101)
    for j in range(46):
        x=-150+j*8
        if x<a+5 or x>b-5 or j%7==0 or i%6==0:
            continue
        h=r.uniform(1,4)
        if i<7 and -68<x<72:
            h+=r.random()**2*27
        plot(x,y,6.5,6.3,h,100.9)
        if h>10:
            plot(x,y,4,4,4,100.9+h)
        elif j%3:
            plot(x+1,y,3,4,1,100.9+h)
for x,y,h in [(6,-91,61),(63,-104,42),(-36,-110,36)]:
    for j in range(4):
        plot(x,y,11-j*2,10-j*2,h/4,101+j*h/4)
    tin("zinc",-x,y,101+h,.6,12)
for i in range(14):
    x=-30+i*15
    plot(x,120,9,r.randrange(21,48),2,99.5)
    plot(x,115,6,18,3,101.5)
for i in range(7):
    y=-16+i*16
    x=coast(y)[0]
    plot(x-15,y,34,7,2,99.5)
    plot(x-14,y,22,4,3,101.5)
for i in range(10):
    for j in range(8):
        plot(-251+i*8,-135+j*8,7,7,r.uniform(2,11),99.5)
plot(-242,-66,30,32,7,99.5,"slate")
for j in range(12):
    plot(-244+4*j,-74,3,6,4+(j*7)%9,99.5)
for j in range(5):
    plot(-205+j*9,116,7,15,2,99.5)
    plot(-205+j*9,117,5,9,2,101.5)
plot(-187,107,49,7,2,99.5,"slate")
for j in range(3):
    plot(-187+6*j,105,4,3,5,101.5)
# Double pylon suspension bridge over the western channel of the miniature.
def span(x,z,dy=0):
    return -x,-58+.35*(x+250)+dy,z

beam("model",span(-251,108),span(-101,108),9,2)
for d in (-4,4):
    for x in (-217,-152):
        beam("model",span(x,100,d),span(x,132,d),3)
        beam("model",span(x,130,-4),span(x,130,4),3)
    for start,end,l,h,sag in [(-251,-217,110,132,4),(-217,-152,132,132,16),(-152,-101,132,110,4)]:
        pts=[]
        for j in range(17):
            u=j/16
            x=start+(end-start)*u
            p=span(x,l+(h-l)*u-4*sag*u*(1-u),d)
            pts.append(p)
            if j%2:
                rod("model",span(x,108,d),p,.23,5)
        cable("model",pts,.52)
# Amber circuit on standoffs, with a spur to the east.
path=[(-111,3),(-69,71),(-26,90),(49,74),(93,46),(118,17),(110,-35),(76,-60),(10,-53),(-55,-50),(-111,3)]
for line in (path,[path[5],(159,11),(201,-19)],[path[3],(27,18),(-7,0),path[8]]):
    cable("signal",[(-x,y,108) for x,y in line],.83)
    for x,y in line:
        tin("brass",-x,y,101,3.4,7)
        tin("signal",-x,y,108,2.8,2.5)

# Chamfered end covers and recessed service lights.
for d in (-1,1):
    for k in (-1,1):
        box("steel",d*243,k*149,74,54,33,39,7)
        box("hazard",d*244,k*167,68,47,4,6,1)
        box("dark",d*207,k*161,92,51,7,8,1)
        box("signal",d*207,k*166,92,40,3,3)
        for j in range(3):
            box("zinc",d*(228+j*15),k*146,95,9,12,4)


g="BridgeFit"
# Console depth in cm relative to the southern glazing.
for bay in (-475,0,475):
    box("steel",bay,172,75,452,94,13,3)
    box("dark",bay,174,68,450,100,6)
    for d in (-1,1):
        x=bay+d*190
        box("painted",x,162,34,64,72,68,4)
        for z in (13,34,55):
            box("dark",x,201,z,55,5,19)
            box("zinc",x,205,z+4,26,3,3)
        box("brass",bay+156*d,224,73,34,3,6)
    for col in (-1,0,1):
        x=bay+col*141
        height=124 if bay else 137
        box("dark",x,148,height,140,15,83 if bay else 103,3)
        box("screen",x,157,height,132,4,74 if bay else 94)
        for j in range(-4,5):
            box("grid",x+j*14,159.3,height,.4,.4,65,0)
            box("grid",x,159.4,height+j*7,126,.5,.35,0)
        label(x,161,height+29,["FLOW   24 H","GREYLINE    04","CROP   INDEX"][col+1],4,"phosphor","back")
        if not bay and col==1:
            for i in range(7):
                u=x-43+14*i
                beam("phosphor",(u,161,height-25),(u+10,161,height+19),.8)
                for j in range(6):
                    v=height-25+7*j
                    beam("grid",(u+j*1.5,161,v),(u+13+j*1.5,161,v+3),1)
            cable("phosphor",[(x+i,162,height+j) for i,j in [(-41,-8),(-9,11),(9,6),(31,15),(37,-9),(7,-19),(-41,-8)]],1)
        elif bay and col==0:
            for i in range(17):
                h=6+(13*i)%35
                box("phosphor",x-55+i*4,161,height-21+h/2,2,.5,h,0)
            for j in range(8):
                box("grid",x+34,161,height-18+5*j,22+j,.5,2,0)
        elif not bay and col==0:
            for ax in (-15,15):
                for row in [-1,0,1]:
                    box("phosphor",x+ax,161,height-4+row*16,22,.6,12,0)
            for j in range(6):
                box("phosphor",x+46*(1 if j%2 else -1),161,height-19+j*7,17,.5,3,0)
        elif col==1:
            for j in range(6):
                beam("phosphor",(x,161,height-25),(x,161,height+17),1)
                beam("phosphor",(x,161,height+j*6-22),(x+(-1)**j*16,161,height+j*6-11),3)
                box("phosphor",x-38,161,height-22+j*7,18+j,.6,1,0)
        else:
            cable("phosphor",[(x-57+j*3,161,height+r.uniform(-9,10)+sin(j*.4)*7) for j in range(39)],.7)
            for j in range(27):
                box("phosphor",x-55+j*4,161,height-24,2,.5,r.uniform(1,9),0)
        box("dark",x,198,83,85,25,3)
        for j in range(12):
            for k in range(3):
                box("slate" if j else "signal",x+j*6-34,191+k*6,85,5,4,1,0)
    for x in (bay-97,bay+97):
        tin("steel",x,284,6,5,44)
        for j in range(5):
            a=j*pi*.4
            beam("dark",(x,284,10),(x+32*cos(a),284+32*sin(a),4),5)
        box("dark",x,284,50,61,59,13,3)
        box("steel",x,313,82,59,13,72,3)
        box("dark",x,322,94,48,6,32,2)
        box("rust",x,326,94,45,3,5)
        for d in (-1,1):
            box("dark",x+d*31,286,70,6,39,7)
            box("steel",x+d*31,286,59,5,8,21)
for d in (-1,1):
    for i in range(4):
        x=d*(985+i*157)
        box("steel",x,143,149,152,111,298,6)
        for j in range(7):
            z=28+39*j
            box("dark",x,202,z,139,7,35)
            for k in range(6):
                box("slate",x-37,206,z-10+k*4,52,3,2,0)
                box("phosphor" if k%2 else "signal",x+12+k*8,207,z,3,3,3)
    for j in range(6):
        box("tread",d*819,426-j*42,9+j*18,190,43,18)
        box("warm",d*819,448-j*42,13+j*18,143,2,3)
    box("tread",d*819,135,101,190,161,14)
    for x in (d*728,d*911):
        rod("brass",(x,434,114),(x,210,211),4)
        for j in range(4):
            rod("brass",(x,434-j*72,16+j*30),(x,434-j*72,114+j*31.2),3)
    for i in range(6):
        box("dark",d*1730,233+i*170,199,42,151,374,6)
        for j in range(8):
            box("steel",d*1705,233+i*170,112+22*j,16,128,9)
for i in range(-5,6):
    box("steel",i*300,770,478,22,1480,26)
    for y in (282,810,1190):
        box("dark",i*300,y,454,222,56,20,4)
        box("warm",i*300,y,443,202,18,4)
for j in range(-4,5):
    box("brass",j*130,1004,1,116,3,1,0)

# Raised access floor and service cabinets.
for d in (-1,1):
    for i in range(10):
        y=88+145*i
        box("zinc",d*691,y,.8,4,137,1,0)
        box("hazard",d*701,y,.8,5,93,1,0)
        for j in range(6):
            box("slate",d*(155+280*j),y,.4,277,142,.64,0)
    for i in range(4):
        x=d*(985+157*i)
        box("painted",x,145,333,153,137,58,6)
        box("warm",x,215,334,109,4,7)
        box("steel",x,232,42,151,76,81,6)
        box("zinc",x,273,46,121,6,49,3)
        box("dark",x,277,61,34,5,8)
        for j in range(3):
            box("hazard",x-43+j*41,279,32,18,5,4)
        box("dark",x,348,374,143,652,40,6)
        box("warm",x,348,351,21,471,7)
    for i in range(4):
        x=d*(230+351*i)
        box("steel",x,1467,226,346,28,413,9)
        box("painted",x,1447,245,313,21,302,8)
        box("signal",x,1430,390,183,8,4)
        for j in range(9): box("dark",x,1430,126+12*j,243,15,6)
    for i in range(15):
        box("hazard",d*(737+i*28),483,1.3,13,59,1,0,33)
    for i in range(3):
        x=d*(1281+136*i)
        box("painted",x,550,53,129,122,103,6)
        box("zinc",x,550,104,132,126,9,3)
        for q in (-1,1):
            box("brass",x+q*46,550,57,8,128,108)
            box("dark",x,550+q*62,64,53,6,14)

# Metal console shrouds, storage bins, operator inputs and side-mounted radio sets.
for bay in (-475,0,475):
    for col in (-1,0,1):
        x=bay+col*141
        box("zinc",x,222,70,136,6,16,1)
        box("dark",x,227,71,81,5,6)
        box("warm",x,231,71,22,2,2)
        for k in (-1,1):
            tin("steel",x+52*k,198,82,7,4)
            tin("brass",x+52*k,198,86,5,3)
        for row in range(3):
            box("painted",x,200,13+19*row,132,42,18,1)
            box("steel",x,222,17+19*row,32,3,4)
    for d in (-1,1):
        x=bay+d*203
        box("steel",x,190,97,25,32,33,3)
        for j in range(8): box("dark",x,207,91+2*j,17,3,1)
        tin("dark",x,190,112,1,32)
        for y in (234,371):
            box("brass",bay+d*157,y,1.5,66,3,2)
for d in (-1,1):
    for i in range(4):
        x=d*(985+i*157)
        for j in range(4):
            z=114+j*44
            box("zinc",x,210,z,128,10,37,3)
            box("dark",x,219,z,105,10,27,2)
            for k in range(12):
                box("steel",x-44+k*5,226,z,3,6,20)
            for k in range(3):
                box("signal" if k else "phosphor",x+27+8*k,226,z+6,4,4,4)
        box("honey",x,224,310,106,10,5)
    for j in range(8):
        x=d*(344+j*92)
        box("dark",x,1022,1.7,88,31,2,0)
        for k in range(6):box("zinc",x+k*13-34,1022,3,4,25,2,0,21)


g="Citadel"
# Seed vault, offset layers of sample cassettes behind a protective cage.
tin("dark",0,3680,944,467,1550)
for i in range(13):
    z=961+119*i
    loop("steel",0,3680,z,514,18)
    loop("honey",0,3680,z+21,487,6)
    for j in range(26):
        a=j*pi/13
        def panel(m,R,H,w,d,h):
            box(m,R*sin(a),3680-R*cos(a),z+H,w,d,h,2,j*180/13)
        panel("honey",474,66,107,31,78)
        panel("brass",495,55,91,8,6)
        panel("signal",495,88,69,6,3)
        if j%2==0: panel("steel",511,62,13,20,116)
for z in (955,1510,2290):
    tin("steel",0,3680,z,575,63)
    loop("hazard",0,3680,z+34,575,11)
    for i in range(24):
        a=i*pi/12
        tin("dark",565*cos(a),3680+565*sin(a),z+58,4,87)
    loop("brass",0,3680,z+145,565,4)
for d in (-1,1):
    for i in range(-2,7):
        z=735+i*263
        x=d*(1420-80*i)
        for j in range(3):
            y=3130+j*501
            def plate(m,X,Y,Z,w,l,h,b):
                s.box(g,m,(X,Y,Z),(w,l,h),bevel=b,rot=(0,-17*d,0))
            plate("dark",x,y,z,623,501,280,12)
            plate("porcelain" if i!=1 else "hazard",x,y,z,674,477,256,20)
            plate("steel",x+330*d,y,z+5,33,341,139,6)
            for q in range(4):
                plate("zinc",x+d*(353-9*q),y,z-30+30*q,18,286,9,1)
        plate("porcelain" if i!=1 else "hazard",x,2865,z,646,46,266,5)
        for q in (-1,1):
            for k in (-1,1):
                X=x+224*q-25*k*d
                Z=z+67*d*q+83*k
                rod("dark",(X,2836,Z),(X,2850,Z),8)
                rod("zinc",(X,2834,Z),(X,2840,Z),4)
        plate("steel",x,2839,z,3,9,263,1)
        for k in (-1,1):
            plate("steel",x+k*315,2844,z+k*d*96,7,14,251,1)
        if i<1:
            plate("hazard",x+150*d,2836,z+46,46,8,270,1)
    for j in range(3):
        x=d*(673+j*98)
        rod("steel",(x,3410,946),(x,3410,2450),43)
        for z in range(985,2430,203): tin("zinc",x,3410,z,49,22)
    for i in range(5):
        box("porcelain",d*(184+365*i),3660,2463,354,1630,96,16)
        box("steel",d*(184+365*i),3660,3048,354,1640,90,16)
        box("warm",d*(184+365*i),2837,3047,285,8,10)
    box("steel",d*1430,2912,2765,771,98,513,24)
    box("hazard",d*1770,2858,2765,46,12,437)
    label(d*1410,2858,2780,"04" if d>0 else "GL",242,"bone")
    for j in range(3):
        x=d*(840+303*j)
        box("zinc",x,3760,3185,278,930,214,27)
        for y in (3480,3760,4040):
            tin("dark",x,y,3288,111,12)
            loop("steel",x,y,3301,98,6)
            for i in range(-4,5): box("steel",x+i*18,y,3305,6,151,5)
    for j in range(2):
        x=d*(625+963*j)
        tin("steel",x,3210,3090,21,379-j*180)
        tin("signal",x,3210,3469-j*180,16,32)
box("dark",0,3770,3201,1110,861,240,25)
tin("steel",0,3770,3310,310,133)
tin("dark",0,3770,3440,69,296)
box("steel",0,3770,3730,900,72,168,22)
for i in range(-7,8): box("zinc",i*54,3727,3730,25,17,132)
tin("zinc",0,3770,3800,11,323)
tin("signal",0,3770,4123,14,23)

# Front inspection collar and independent ground shoes.
for d in (-1,1):
    box("concrete_dark",d*1610,3250,61,735,826,116,19)
    for i in range(4):
        x=d*(1325+i*185)
        box("steel",x,2842,96,158,77,165,7)
        for j in range(6): box("zinc",x,2800,48+j*19,129,12,7)
    for i in range(3):
        x=d*(590+i*52)
        rod("zinc",(x,3090,940),(x,3090,2420),23)
        for z in range(980,2400,176): tin("steel",x,3090,z,26,17)
    for i in range(5):
        x=d*(198+i*362)
        box("dark",x,2817,2470,355,174,101,11)
        box("steel",x,2740,2460,343,40,62,4)
        box("warm",x,2760,2414,147,28,8)
        box("steel",x,2830,3046,355,145,94,9)
        box("zinc",x,2830,3150,6,6,128)
        for z in (3150,3210):box("steel",x,2830,z,365,7,7)
    for x in range(112,1060,224):
        box("dark",d*x,2904,2750,10,18,501)
    for z in (2570,2925): box("steel",d*547,2904,z,1080,15,10)
    for i in range(3):
        x=d*(905+i*118)
        box("warm",x,3090,2900,78,22,18)
    # Lower entrance surround, kept west of the exterior stair.
    x=-620+d*253
    box("steel",x,2792,145,67,60,281,7)
    box("hazard",x,2756,141,14,14,233)
    beam("porcelain",(-620+d*395,2785,33),(-620+d*302,2785,423),117,67)
    box("steel",-620+d*389,2760,36,194,106,62,5)
    box("warm",-620+d*389,2701,51,109,9,13)
    for i in range(4):
        box("steel",d*(760+i*123),3019,814,119,60,346,5)
        for j in range(8):box("zinc",d*(760+i*123),2986,723+j*23,97,9,6)
box("steel",-620,2781,425,734,80,145,11)
box("dark",-620,2736,431,450,20,84)
label(-620,2721,434,"04   /   SEED VAULT",39,"bone")
box("signal",-620,2736,367,220,23,11)
for z in (1520,1635):
    loop("brass",0,3680,z,669,5,64)
for i in range(32):
    a=pi*i/16
    x,y=sin(a),-cos(a)
    box("tread",616*x,3680+616*y,1514,134,128,14,2,i*11.25)
    tin("brass",666*x,3680+666*y,1515,4,121)
    beam("steel",(545*x,3680+545*y,1409),(646*x,3680+646*y,1509),12)


def lintel(x,y,w,h,m="steel"):
    for d in (-1,1):
        box(m,x+d*w,y,h*.4,33,43,h*.8,6)
        beam(m,(x+d*w,y,h*.8),(x+d*(w-h*.2),y,h),35,43)
        box("honey",x+d*w,y,h*.33,9,46,h*.42)
    box(m,x,y,h,2*w-h*.4,42,33,5)
    box("signal",x,y,h-15,w,23,5)

g="Gatehouse"
for d in (-1,1):
    x=d*864
    box("dark",x,-9110,451,833,402,893,48)
    for q in (-1,1):
        for i in range(4):
            box("porcelain" if i!=2 else "hazard",x,-9110+q*207,91+i*161,803,78,155,9)
        for j in range(3):
            s.box(g,"concrete",(x+d*(255-60*j),-9110+q*(403-56*j),129+201*j),(302,221,222),bevel=15,rot=(-q*15,-d*16,0))
        box("steel",x,-9110+q*235,712,841,107,137,23)
        for i in range(-3,4):
            box("honey",x+i*104,-9110+q*291,720,94,8,53)
            box("dark",x+i*104,-9110+q*298,720,95,7,6)
        box("porcelain",x,-9110+q*224,849,902,194,141,28)
        lintel(d*619,-9110+q*269,125,304)
        box("steel",d*619,-9110+q*247,136,216,12,271)
        for j in range(5):
            box("zinc",d*619,-9110+q*256,38+49*j,159,12,43)
        box("hazard",d*421,-9110+q*165,403,49,84,806)
        for j in range(7): box("signal",d*421,-9110+q*213,58+j*115,16,13,64)
        for j in range(6):
            box("hazard",d*(1490+430*j),-9110+q*51,295,425,25,80)
            s.box(g,"concrete_dark",(d*(1630+430*j),-9110+q*118,230),(77,184,512),bevel=9,rot=(-q*14,0,0))
    tin("steel",x,-9110,912,155,76)
    box("painted",x,-9110,1040,266,208,129,26)
    for j in (-1,1):
        rod("steel",(x+j*48,-9180,1042),(x+j*48,-9500,1150),15)
        rod("dark",(x+j*48,-9450,1133),(x+j*48,-9515,1155),22)
    tin("zinc",d*560,-9100,890,8,363)
    tin("signal",d*560,-9100,1253,11,19)
    for j in range(10):
        box("hazard",d*(366-j*80),-9390,5,41,125,3,0,24)
g="Hydro"
for d in (-1,1):
    for n in (-1150,-3350,-5550):
        x=d*514
        y=n-777
        box("steel",x,y,88,86,36,161,8)
        box("porcelain",x,y,120,94,52,88,9)
        box("screen",x,y-27,127,74,4,46)
        for i in range(12):
            h=r.randint(5,28)
            box("phosphor",x-28+i*5,y-30,109+h/2,3,2,h)
        for j in (-1,1):
            tin("brass",x+j*31,y,10,6,69)
            box("signal",x+j*31,y-28,94,9,3,6)
        for i in range(7):
            y=n-718+239*i
            box("zinc",d*493,y,28,18,232,12)
            box("honey",d*493,y,35,8,97,4)
            box("steel",d*493,y-99,29,23,23,19)
g="Glassworks"
for d in (-1,1):
    for y in (-1839,1839):
        lintel(0,y,153,337,"porcelain")
        box("hazard",d*233,y,367,119,28,46,5)
    for z in (198,234):
        rod("zinc",(d*348,-1842,z),(d*348,1842,z),11)
    for y in range(-1760,1800,320):
        box("steel",d*349,y,215,34,24,88)
        box("hazard",d*349,y,215,36,26,15)
        beam("steel",(d*340,y,310),(d*153,y,568),11)
        box("warm",d*189,y,483,11,203,6)
g="Habitat"
lintel(0,-506,154,324,"porcelain")
for d in (-1,1):
    for i in range(4):
        x=d*(181+i*70)
        # Leave the lodge glazing, sill and head flashing clear.
        box("porcelain",x,-488,63,67,38,74,6)
        box("porcelain",x,-488,322,67,38,108,7)
        box("hazard",x,-511,299,68,12,34)
        for j in range(4): box("dark",x,-511,42+13*j,52,13,6)
    for y in (-421,-230,230,421):
        box("porcelain",d*453,y,179,58,57,353,8)
        beam("porcelain",(d*453,y,351),(d*256,y,537),67,57)
        beam("hazard",(d*409,y,392),(d*361,y,438),72,62)
    box("steel",d*446,0,118,31,854,30)
    box("honey",d*465,0,115,7,399,7)
    box("porcelain",d*303,0,497,161,830,75,13)
    box("steel",d*149,85,557,254,544,93,12)
    for y in (-34,204):
        tin("dark",d*149,y,604,104,7)
        loop("zinc",d*149,y,614,103,6)
        for i in range(-5,6): box("zinc",d*149+16*i,y,617,6,136,6)
    for y in (-294,300):
        box("steel",d*266,y,313,199,55,26,5)
        box("warm",d*266,y,298,175,32,4)
    rod("brass",(d*378,-404,311),(d*378,404,311),7)

g="Gatehouse"
for d in (-1,1):
    for q in (-1,1):
        for j in range(3):
            x=d*(1119-60*j)
            y=-9110+q*(521-56*j)
            z=129+201*j
            for a in (-1,1):
                s.box(g,"steel",(x+a*108,y,z),(10,17,181),bevel=2,rot=(-q*15,-d*16,0))
            s.box(g,"hazard" if j==1 else "bone",(x,y,z),(193,19,173),bevel=7,rot=(-q*15,-d*16,0))
        for i in range(4):
            x=d*(507+i*73)
            box("steel",x,-9110+q*303,467,64,17,182)
            for j in range(7): box("zinc",x,-9110+q*318,404+j*21,52,14,9)
        for i in range(6):
            x=d*(513+135*i)
            box("bone",x,-9110+q*328,850,129,28,116,7)
            box("dark",x,-9110+q*346,872,56,9,17)
        box("steel",d*1344,-9110+q*119,401,146,121,822,12)
        for i in range(9): box("hazard",d*1344,-9110+q*188,42+i*83,96,22,38)


g="Forge"
lintel(0,-1011,262,483,"hazard")
for d in (-1,1):
    for j in range(3):
        box("porcelain",d*(354+137*j),-970,163,125,55,312,9)
        box("steel",d*(354+137*j),-1001,162,91,19,197,6)
        for k in range(10): box("zinc",d*(354+137*j),-1014,81+k*18,81,5,7)
    box("hazard",-266,24+d*32,414,842,11,73)
    for j in range(16):
        box("dark",-627+48*j,24+d*41,413,19,6,53,1,0)
    box("hazard",-321,24+d*56,368,157,30,78,8)
    for j in range(4):
        rod("zinc",(-369+j*32,24+d*62,366),(-369+j*32,24+d*82,366),9)
rod("steel",(-442,24,121),(-205,24,121),42,48)
for i in range(8):
    x=-408+i*23
    rod("hazard" if i in (0,7) else "zinc",(x,24,121),(x+6,24,121),62,40)
    for j in range(24):
        a=j*pi/12
        beam("steel",(x,24+43*sin(a),121+43*cos(a)),(x+15,24+58*sin(a+.22),121+58*cos(a+.22)),6)
for j in range(12):
    a=j*pi/6
    rod("brass",(-446,24+32*sin(a),121+32*cos(a)),(-440,24+32*sin(a),121+32*cos(a)),3)
g="Vault"
for j in range(-3,4):
    x=j*74
    tin("steel",x,0,106,34,17)
    tin("steel",x,0,257,34,22)
    tin("honey",x,0,123,24,134)
    for z in range(132,258,24):
        loop("brass",x,0,z,28,3,20)
        loop("signal",x,0,z+5,25,1,20)
    for d in (-1,1):
        tin("zinc",x+d*29,0,122,3,138)
        box("steel",x,d*127,62,72,14,78,4)
        box("screen",x,d*136,69,52,4,33)
        for k in range(6):
            box("phosphor",x,d*139,58+k*4,r.randint(12,40),1,1)
for d in (-1,1):
    for y in (-487,487):
        box("porcelain",d*544,y,241,98,95,482,12)
        box("hazard",d*544,y,321,103,102,45)
        box("signal",d*544,y-49,203,9,7,168)
    for i in range(6):
        x=d*(97+i*176)
        box("steel",x,0,538,169,922,33,4)
        box("warm",x,0,519,8,776,5)

# Lab axes relative to the research floor. Leave both doors and use traces clear.
g="LabFit"
for x in (-492,-282,-71,143):
    for y in (-213,0,213):
        box("porcelain",x,y,316,201,205,11,4)
        box("steel",x,y,308,182,54,8,3)
        for q in (-1,1): box("warm",x,y+q*12,303,149,11,3)
for d in (-1,1):
    y=411*d
    for x in (-562,-237,41,240):
        box("porcelain",x,y,158,41,54,312,8)
        box("hazard",x,y,233,44,57,22)
    for x in (-395,142):
        box("steel",x,y,266,226,42,64,7)
        for i in range(12): box("zinc",x-88+i*16,y,266,6,48,43)
    for i in range(3):
        x=291+i*104
        box("steel",x,y,119,9,41,229)
    for i in range(4): box("warm",423,-317+i*210,212,210,7,5)
for y in (-276,-125,26,177):
    box("steel",577,y,212,12,145,103,4)
    for j in range(2):
        box("zinc",517,y,160+52*j,126,146,5)
        box("warm",521,y,205+52*j,62,138,4)
        for k in range(5):
            tin("bone",516,y-55+27*k,163+52*j,10,13)
            for q in range(4):
                beam("leaf" if q%2 else "olive",(516,y-55+27*k,175+52*j),(516+11*cos(q*1.57),y-55+27*k+11*sin(q*1.57),193+52*j),6)
# Illuminated sample rotor & stereoscope on either side of the existing station.
tin("steel",136,0,96,26,10)
loop("phosphor",136,0,106,21,1,24)
for i in range(10):
    a=i*pi/5
    x=136+16*sin(a)
    y=16*cos(a)
    tin("zinc",x,y,106,3,9)
    tin("honey",x,y,115,2.8,6)
    tin("dark",x,y,121,3,2)
box("porcelain",234,0,101,32,42,10,3)
rod("steel",(234,-11,104),(234,-11,146),5)
box("dark",234,0,119,24,28,3)
rod("porcelain",(234,-11,146),(234,9,146),8)
for d in (-1,1):
    rod("dark",(234+d*5,6,147),(234+d*5,16,159),3)
tin("zinc",234,6,126,4,15)

# Upper cylindrical seed drum, with a suspended inspection gallery.
g="Vault"
tin("dark",0,0,298,251,231)
for i in range(32):
    a=i*pi/16
    x,y=sin(a),-cos(a)
    box("brass",x*251,y*251,411,47,12,206,2,i*11.25)
    for j in range(5):
        z=331+j*38
        box("honey",x*260,y*260,z,45,9,32,2,i*11.25)
        box("signal",x*266,y*266,z+11,28,5,3,0,i*11.25)
    if i%2==0:
        tin("steel",x*272,y*272,300,6,221)
        tin("zinc",x*350,y*350,322,3,82)
    box("tread",x*307,y*307,310,62,112,12,1,i*11.25)
for z in (292,513):
    tin("steel",0,0,z,284,16)
    loop("hazard",0,0,z+7,284,4)
for z in (360,403): loop("brass",0,0,z,350,3)
for d in (-1,1):
    for i in range(6):
        x=d*(347+107*i)
        for j in range(4):
            box("steel",x,708,55+j*66,104,139,63,4)
            box("zinc",x,635,57+j*66,91,9,54,3)
            box("dark",x,628,63+j*66,35,6,12)
            box("honey",x+29,628,46+j*66,11,6,6)
    beam("steel",(d*535,0,555),(d*315,0,313),37)
    for y in (-487,487):
        beam("zinc",(d*544,y,386),(d*387,y,530),41)

g="Habitat"
for i in range(5):
    y=-380+i*190
    for d in (-1,1):
        beam("porcelain",(d*396,y,249),(d*294,y,353),29,37)
        box("porcelain",d*390,y,252,31,39,63,3)
        box("hazard",d*389,y,254,35,42,11)
        box("porcelain",d*238,y,345,134,41,27,4)
    box("steel",0,y,352,364,49,22,4)
    box("warm",0,y,339,207,16,5)
    if i!=4:
        for x in (-256,0,256):
            box("bone",x,y+95,367,252,176,13,5)
for d in (-1,1):
    box("bone",d*207,427,191,53,33,226,6)
    box("hazard",d*207,406,256,53,11,17)
    box("dark",d*206,406,170,32,11,63)
    for j in range(4): box("zinc",d*206,399,151+j*10,25,6,4)
box("porcelain",0,425,307,443,59,61,8)
box("warm",0,399,274,314,12,6)
g="Forge"
for d in (-1,1):
    box("hazard",d*582,-970,421,373,118,233,15)
    box("steel",d*566,-1037,423,319,19,169,8)
    for i in range(9):
        box("zinc",d*568,-1053,365+15*i,293,17,7)
    box("hazard",d*340,-1004,274,97,98,541,11)
    beam("hazard",(d*340,-1004,454),(d*235,-1004,563),81,104)
    for i in range(5):
        s.box(g,"bone",(d*342,-1060,66+38*i),(86,7,15),bevel=2,rot=(0,d*21,0))
    box("steel",d*617,-1014,290,167,59,27,4)
    box("warm",d*617,-1044,288,111,6,11)
box("hazard",0,-1004,545,513,104,74,11)
label(0,-1061,545,"04    /    SERVICE",39,"dark")


bake_labels(s)
materials={key:bpy.data.materials.new(key) for key in sorted({k for geo in s.groups.values() for k in geo.slots})}
for name,geo in s.groups.items():
    geo.vertices=[(y,-x,z) for x,y,z in geo.vertices]
    obj=make_part("SM_"+name,geo,(0,0,0),collection(name),materials,smooth=True)
    export_part(obj,[],out)
bpy.ops.wm.save_as_mainfile(filepath=str(out/"Bastion.blend"))
