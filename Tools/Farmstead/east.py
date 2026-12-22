"""Blender background export of the eastern district. Coordinates in cm E,N,Z."""
from pathlib import Path
import sys, bpy
from math import sin,cos,pi,tau,sqrt
from mathutils import Vector as V
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/"M04/Warehouse"))
from build_station import Station,bake_labels,make_part,export_part,collection
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system="METRIC"
out=here.parents[1]/"Saved/East"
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
    if m=="hair":
        curve=[V(q) for q in points]
        knots=[curve[0],*curve,curve[-1]]
        points=[]
        for a,b,c,d in zip(knots,knots[1:],knots[2:],knots[3:]):
            for j in range(4):
                t=j/4
                points.append(b+.5*t*((c-a)+t*(2*a-5*b+4*c-d+t*(3*b-a-3*c+d))))
        points.append(curve[-1])
    pts=[V(p[:3]) for p in points];rings=[];u=V((0,1,0))
    for i,p in enumerate(pts):
        t=(pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]).normalized()
        if abs(t.dot(u))>.97:u=V((1,0,0))
        v=t.cross(u).normalized();u=v.cross(t).normalized()
        rings.append([p+points[i][3]*(u*cos(j*tau/n)+v*sin(j*tau/n)) for j in range(n)])
    surface(m,rings)

def medic():
    # Separated bodice, apron, piping, puff sleeves and loop braids.
    lathe("rose",[(0,0,z,w,d) for z,w,d in [(49,29,22),(51,30,23),(76,22,16),(90,15,11),(103,16,12),(118,21,15),(125,20,12),(129,14,10),(131,7,7)]])
    lathe("linen",[(0,0,53,30,23.5),(0,0,55,30,23.5),(0,0,56,29,23)])
    lathe("linen",[(0,0,88,17,12.9),(0,0,91,17,13),(0,0,96,16,12.5)])

    # Apron cloth curved around the dress
    rows=[(56,29.5,23.6),(76,23,17.1),(89,17,12.9),(96,17,13),(103,17,13),(118,22,16),(121,22,15)]
    for (z,w,d),(Z,W,D) in zip(rows,rows[1:]):
        for j in range(-10,10):
            def bib(t,a,b,c):return (b*sin(t*.112),-c*cos(t*.112)-.35,a)
            pts=[bib(j,z,w,d),bib(j+1,z,w,d),bib(j+1,Z,W,D),bib(j,Z,W,D)]
            s.groups[g].append("linen",pts,[(0,1,2,3)])
    tin("skin",0,0,127,6,13)
    oval("berry",0,3,152,17.7,15.6,19)
    lathe("skin",[(0,y,z,w,d) for y,z,w,d in [(-8,133,2,3),(-5,136,8,7),(-3,140,12,10),(0,147,15.7,14),(0,155,16,14.5),(0,161,13,12),(0,165,7,8)]],48)
    oval("skin",0,-13.6,143.4,.86,1.1,1.05)
    strand("lip",[(-3.6,-12.63,140.4,.12),(-1.6,-13.19,139.8,.23),(0,-13.31,139.65,.21),(1.9,-13.13,139.9,.2),(3.5,-12.65,140.5,.07)])
    for d in (-1,1):
        oval("skin",d*15,0,146,2.5,2,4.3)
        oval("blush",d*15,-1.65,146,1.4,.6,2.4)
        oval("blush",d*9,-11.46,144.9,2,.38,.64)
        x=d*6.85
        oval("linen",x,-12.42,149,4.22,1.62,3.69)
        oval("ink",x,-13.76,149,2.85,.74,3.52)
        oval("iris",x,-14.19,148.68,2.47,.61,3.06)
        oval("ink",x,-14.65,149.03,1.47,.31,2.36)
        oval("linen",x-.76,-15,150.5,.74,.18,.78)
        oval("frost",x+.78,-14.82,147.46,.37,.16,.33)
        strand("ink",[(d*a,b,c,r) for a,b,c,r in [(2.5,-14,149.6,.12),(4,-14.5,151.9,.45),(7,-13.8,152.6,.68),(9.5,-12.9,152,.61),(11,-12,151,.54),(13,-11.7,152.5,.05)]])
        strand("berry",[(d*3,-14.6,155,.1),(d*6,-13.7,156.3,.54),(d*9,-12.4,156.5,.42),(d*11,-10.7,155.5,.1)])
        for i in range(3):
            x=d*(2.65+i*5.7)
            strand("hair",[(x*.5,2,168,5),(x,-6,167,5.8),(x,-11+i*2,163,5.4),(x+d*1.3,-12+i*2,159-i,3.3),(x-d*1.3,-12+i*2,157-i,1.25),(x-d*2,-12+i*2,159-i,.12)],20)
            strand("shine",[(x-1,-15+i*2,165,.08),(x,-16.4+i*2,163.5,.47),(x+1,-16+i*2,162.8,.05)])
        braid=[]
        for j in range(33):
            a=tau*j/32
            braid.append((d*(18+12*sin(a)-6*cos(a)),8+5*cos(a),131+12*cos(a)+3*sin(a),2.7+1.1*cos(a)))
        strand("hair",braid)
        oval("berry",d*12,11,143,5,4,5)
        oval("rose",d*21,0,118,9,10,11)
        oval("rose",d*23,-1,113,7,8,7)
        tin("blush",d*23,-1,107,6.8,4)
        strand("skin",[(d*23,-1,109,5.7),(d*24,-3,99,5.2),(d*24,-6,90,4.5),(d*23,-9,87,4.6),(d*17,-16,82,4),(d*8,-21,78,3.1)],20)
        oval("skin",d*6,-22,77,5,3,3.7)
        for j in range(4):oval("skin",d*(2+j*1.3),-23,76,1,1.6,2.6)
        strand("linen",[(d*12,-12,116,2.5),(d*13,-9,125,2.3),(d*13,0,130,2.2),(d*13,9,124,2.4)])
        strand("linen",[(0,-11,125,.3),(d*6,-10,127,3),(d*7,-5,131,1)])
        oval("linen",d*13,14,92,10,5,6)
        x=d*10
        lathe("skin",[(x,0,z,w,w) for z,w in [(7,3.4),(18,4),(30,5.6),(43,5.1),(55,7.5)]])
        tin("linen",x,0,6,4.5,12)
        oval("linen",x,-3,5,5.5,10,5)
        box("blush",x,-3,1.6,11,19,3,1.4)
    lathe("linen",[(0,2,164,15,12),(0,1,171,18,13),(0,3,178,14,8),(0,3,179,12,7)])
    for k in (0,1):box("hair",0,-12.3,171,8 if k else 2.7,1.4,2.7 if k else 8,.4)
    line("blush",[(-17,-17,74),(-9,-21,74),(-9,-22,65),(-13,-21,63),(-17,-19,65),(-17,-17,74)],.4)

g="Joy"
medic()


def station(x,y,z,med):
    shell="porcelain" if med else "alloy"
    box("onyx",x,y,z+8,155,65,16,6)
    box(shell,x,y,z+49,150,62,80,7)
    for a in (-36,36):
        for i in range(3):
            v=z+24+i*24
            box("slate",x+a,y-32,v,69,5,22,2)
            box("nickel",x+a,y-36,v+5,33,5,4,1)
            box("phosphor",x+a+26,y-35,v,6,2,3,.6)
    box("nickel",x,y,z+91,166,79,8,3)
    box("onyx",x,y,z+96,164,77,4,1)
    tin("alloy",x,y+15,z+97,6,38)
    box("alloy",x,y+12,z+149,108,12,65,5)
    box("screen",x,y+5,z+149,102,3,59,1)
    label(x,y+2,z+165,"MED   /   VITALS" if med else "RX   /   UPLINK",8,"phosphor")
    line("phosphor",[(x-43+i*5,y+2,z+144+[0,0,4,-5,13,-7,0,0,0][i%9]) for i in range(18)],.85)
    for i in range(3):box("amber",x-29+i*27,y+2,z+129,20,1,2,.2)
    box("slate",x,y-20,z+101,72,25,5,2)
    for i in range(4):box("nickel",x,y-29+i*6,z+104,63,3,1,.3)
    for i in (-1,1):
        tin("nickel",x+i*66,y,z+98,8,19)
        tin("frost" if med else "amber",x+i*66,y,z+117,7,4)

def bed(x,y,z,med):
    for a in (-1,1):
        for b in (-1,1):
            tin("alloy",x+a*50,y+b*91,z,6,47)
            tin("nickel",x+a*50,y+b*91,z+44,7,25)
        line("nickel",[(x+a*56,y-48,z+45),(x+a*56,y-48,z+82),(x+a*56,y+56,z+82),(x+a*56,y+56,z+45)],3)
    box("alloy",x,y,z+45,123,223,17,7)
    box("linen",x,y,z+61,114,214,19,8)
    box("canvas" if med else "olive",x,y-31,z+71,114,149,12,5)
    box("linen",x,y+75,z+77,84,43,19,9)
    box("nickel",x,y+110,z+93,126,11,104,5)
    box("phosphor",x,y+103,z+122,95,4,6,1)
    if med:
        tin("nickel",x+74,y+84,z,3,213)
        rod("nickel",(x+56,y+84,z+212),(x+77,y+84,z+212),2)
        box("frost",x+58,y+84,z+194,17,9,33,4)
        line("nickel",[(x+58,y+84,z+178),(x+61,y+84,z+98),(x+51,y+44,z+77)],1)

for g,count,title in [("EastRelay",5,"01   /   SIGNAL"),("EastHab",3,"02   /   RESIDENCE"),("EastMedic",4,"03   /   CLINIC")]:
    med=g=="EastMedic";hab=g=="EastHab"
    trim="frost" if med else "amber"
    shell="porcelain" if med else "alloy" if not hab else "wood"
    for i in range(int(hab),count):
        z=(106 if hab else 6)+500*i
        for d in (-1,1):
            bridge=med and i==1
            for h,t in [(58,116),(418,146)]:
                if bridge and h<300:
                    for a,w in ((-510,140),(210,740)):box(shell,a,-630,z+h,w,29,t,4)
                elif i or h>300:box(shell,0,-630,z+h,1160,29,t,4)
                else:
                    for a in (-1,1):box(shell,a*365,-630,z+h,430,29,t,4)
                box(shell,580*d,0,z+h,32,1260,t,5)
            for j in range(-3,4):
                box("onyx",580*d,j*173,z+231,42,17,245,3)
                if not (bridge and j in (-2,-1)) and (i or abs(j)>0):box("nickel",j*155,-632,z+231,14,44,246,3)
            for h in (115,344):
                box(trim,596*d,0,z+h,6,1230,6,1)
                if i and (not bridge or h>300):box(trim,0,-650,z+h,1160,8,7)
            box("onyx",d*550,-610,z+247,106,130,511,15)
            box("nickel",d*550,-684,z+244,58,30,460,9)
            box(trim,d*550,-701,z+241,12,6,347)
            box("gilt",d*550,-630,z+449,134,158,39,6)
            box("onyx",d*330,0,z+473,54,990,22,6)
            box("warm",d*330,0,z+460,21,944,5)
            for j in (-1,1):
                box("nickel",d*605,j*490,z+243,66,72,499,10)
        # A service spine on the blind elevation and an illuminated sill on each bay.
        for d in (-1,1):
            box("onyx",d*505,644,z+244,124,64,507,9)
            box("gilt",d*505,679,z+250,45,16,460,5)
            box("nickel",d*505,687,z+65,93,24,45,5)
            # Leave the clinic glazing clear. Its only cross is on the main entrance.
            def band(mat,h,length,depth,height,offset=630):
                box(mat,d*offset,0,z+h,depth,length,height,min(5,height*.25))
            def garden():
                band("nickel",86,914,114,62,650)
                band("onyx",114,907,93,14,654)
                for j in range(-13,14):
                    oval("leaf" if j%3 else "olive",d*659,j*33,z+132,34,25,23+9*(j%4))
            if med:
                if i==0:
                    band("alloy",385,1130,195,55,675)
                    band("frost",364,1070,12,9,774)
                    for y in (-417,417):
                        rod("nickel",(d*591,y,z+228),(d*744,y,z+362),12)
                elif i==1:
                    for y in (-420,-384,-348,-312,312,348,384,420):
                        box("porcelain",d*634,y,z+237,92,14,278,4)
                    band("nickel",101,934,109,27)
                elif i==2:
                    garden()
                    band("porcelain",354,936,121,18)
                else:
                    for h in (120,319,356,393):
                        band("nickel",h,965,98,16)
                    band("frost",424,1060,105,9)
            elif hab:
                if i==1: garden()
                else:
                    for y in (-410,-366,-322,322,366,410):
                        box("wood",d*627,y,z+229,75,26,262,4)
                    band("gilt",348,1000,126,16)
            else:
                if i==0:
                    for y in range(-400,401,200):
                        box("alloy",d*625,y,z+72,90,186,140,10)
                        box("amber",d*672,y,z+104,6,127,8)
                elif i==1:
                    for j in range(4):
                        y=-432+j*216
                        rod("nickel",(d*640,y,z+95),(d*640,y+216,z+351),10)
                        rod("nickel",(d*640,y,z+351),(d*640,y+216,z+95),10)
                elif i==2:
                    for h in range(128,340,54): band("alloy",h,936,115,19)
                elif i==3:
                    band("alloy",63,995,181,34,670)
                    for y in range(-480,481,160):
                        box("gilt",d*747,y,z+133,8,9,120)
                    for h in (122,191):band("nickel",h,975,10,8,747)
                else:
                    band("onyx",389,1138,216,65,665)
                    band("amber",385,1081,9,10,774)
                    for y in (-411,411):
                        box("gilt",d*625,y,z+222,92,54,309,8)
        for j in range(-2,3):
            x=j*170
            box(shell,x,655,z+230,162,36,416,6)
            box("onyx",x,683,z+245,124,26,340,5)
            for h in range(8):box(trim,x,701,z+115+h*37,76,8,19)
        if not i:
            box("onyx",0,-739,306,486,237,43,11)
            box("nickel",0,-856,312,498,18,20,6)
            box(trim,0,-860,297,425,9,9)
            for d in (-1,1):
                box("alloy",d*203,-713,150,62,146,296,10)
                box(trim,d*203,-788,151,17,7,207,2)
                box("nickel",d*203,-714,30,85,164,60,9)
        if hab:
            box("alloy",0,-697,z+24,1010,168,48,7)
            for j in range(-5,6):
                x=90*j
                box("gilt",x,-769,z+99,6,7,112)
                box("wood",x,-707,z+71,85,57,48,6)
                for k in (-1,0,1):oval("leaf",x+k*23,-709,z+101,18,21,17+5*k)
            rod("nickel",(-465,-770,z+155),(465,-770,z+155),6)
        # Floor panels, recessed aisle strips, rear equipment fascia and overhead trays.
        for j in range(-4,5):
            for k in range(-5,6):
                box("nickel" if med else "wood" if hab else "slate",j*125,k*112,z+.8,124,111,1.5,.5)
        for d in (-1,1):
            box(trim,d*179,0,z+1.7,4,1210,.6,.1)
            box("alloy",d*468,0,z+434,108,1227,88,9)
            for k in range(-4,5):
                box("nickel",d*468,k*131,z+388,107,92,8)
            box("onyx",d*489,591,z+207,121,56,416,9)
            box(trim,d*489,559,z+227,16,10,284)
        box(shell,0,598,z+296,841,36,154,9)
        box("onyx",0,576,z+301,634,19,84,8)
        label(0,564,z+301,("TRIAGE" if not i else ["","OBSERVATION","RECOVERY","INTENSIVE CARE"][i]) if med else (("CREW QUARTERS" if i==1 else "READING LOUNGE") if hab else ["DISPATCH","RADAR","TELEMETRY","NAVIGATION","UPLINK"][i]),38,"phosphor")
        if med:
            for d in (-1,1):
                for j in range(4):
                    x=d*(170+j*67)
                    box("porcelain",x,581,z+205,64,42,82,5)
                    box("alloy",x,558,z+207,55,6,63)
                    for k in range(3):
                        tin("linen",x-16+k*16,550,z+180,6,28)
                        tin("frost",x-16+k*16,550,z+208,6,6)
                if i==1:
                    line("nickel",[(d*237,-100,z+405),(d*237,-100,z+348),(d*237,203,z+348),(d*237,203,z+411)],4)
                    for k in range(9):
                        box("canvas",d*(237+4*(k%2)),117+k*11,z+218,9,13,246,4)
                        loop("nickel",d*237,117+k*11,z+341,6,1,8)
                elif i==2:
                    # Recovery garden and reading lamps
                    box("wood",d*331,206,z+52,184,74,100,9)
                    for k in range(-2,3):
                        oval("leaf",d*331+k*32,206,z+119,26,30,34+9*k)
                    tin("gilt",d*391,184,z+95,4,119)
                    tin("warm",d*391,184,z+206,21,16)
                elif i==3:
                    # Suspended ICU equipment and a bedside ECG screen
                    for k in (-1,1):
                        tin("nickel",d*331+k*47,133,z+232,6,240)
                    box("alloy",d*331,132,z+231,150,68,29,9)
                    box("warm",d*331,130,z+214,112,42,6)
                    box("porcelain",d*331,127,z+172,119,19,82,7)
                    box("screen",d*331,116,z+172,108,5,69)
                    line("phosphor",[(d*331-45+k*6,112,z+170+[0,0,5,-8,21,-9,0,0][k%8]) for k in range(16)],1)
                else:
                    box("alloy",d*122,83,z+115,56,36,8,4)
                    box("screen",d*122,83,z+130,47,7,34,3)
                    for h in range(3):box("phosphor",d*122,79,z+122+h*7,30-5*h,2,2,.5)
        box("onyx",0,-647,z+425,892,44,108,10)
        label(0,-671,z+425,title+"   /   L0"+str(i+1),45,"bone")
        box("nickel",0,0,z+489,1270,1400,22,8)
        if med:
            for a in (-1,1):
                if i:bed(a*331,40,z,True)
                else:station(a*358,120,z,True)
                station(a*290,495,z,True)
            if not i:
                box("porcelain",0,86,z+53,319,70,106,13)
                box("onyx",0,86,z+107,331,78,9,4)
                box("frost",0,50,z+86,290,5,6)
                label(0,48,z+53,"[ E ]   JOY   /   TRIAGE",17,"alloy")
            else:station(0,492,z,True)
        elif hab:
            for a in (-1,1):
                if i==1:
                    bed(a*372,320,z,False)
                    station(a*340,-56,z,False)
                else:
                    box("wood",a*372,320,z+25,119,218,49,8)
                    box("olive",a*372,320,z+57,116,213,24,11)
                    box("olive",a*418,320,z+97,29,214,94,12)
                    for k in (-1,1):box("linen",a*390,320+k*62,z+93,24,53,51,11)
                    box("wood",a*340,-56,z+39,143,60,78,7)
                    tin("gilt",a*340,-56,z+78,4,56)
                    tin("warm",a*340,-56,z+130,26,26)
                    for k in range(4):box("canvas" if k%2 else "olive",a*385,-56,z+81+k*6,31,40,6)
        else:
            for j in range(-2,3):
                x=j*176
                if i==2:
                    box("alloy",x,430,z+41,166,61,82,5)
                    for k in (-1,0,1):
                        tin("nickel",x+49*k,430,z+82,20,112)
                        for h in range(4):tin("phosphor",x+49*k,430,z+94+26*h,21,5)
                elif i==4:
                    box("onyx",x,430,z+110,169,61,220,9)
                    box("screen",x,396,z+127,156,9,159)
                    for k in range(8):
                        h=25+(k*33+19*j)%99
                        box("phosphor",x-62+k*17,389,z+58+h/2,10,4,h)
                else:station(x,430,z,False)
            for a in (-1,1):
                for j in range(3):
                    x=a*449;y=-296+j*190
                    if (i==1 and j!=0) or (i==3 and j!=2):
                        box("alloy",x,y,z+58,126,119,116,11)
                        box("screen",x,y,z+118,109,97,8)
                        for r in (21,40):loop("phosphor",x,y,z+123,r,1)
                        continue
                    box("onyx",x,y,z+146,130,120,292,11)
                    for k in range(10):
                        h=z+25+k*27
                        box("alloy",x,y-61,h,115,14,23,3)
                        box("phosphor" if k%3 else "amber",x+41,y-69,h,13,4,5,1)
                        box("dark",x-11,y-69,h,66,4,9,1)
            if i%2:
                tin("onyx",0,110,z,74,93)
                tin("nickel",0,110,z+93,131,10)
                if i==1:
                    for r in (40,75,110):loop("phosphor",0,110,z+104,r,2)
                    rod("phosphor",(0,110,z+105),(73,183,z+105),2)
                else:
                    for j in range(-4,5):
                        for k in range(-4,5):
                            if j*j+k*k<20:
                                h=13+(17*j+23*k)%54
                                box("gilt" if j==k else "alloy",22*j,110+22*k,z+103+h/2,18,18,h)
            else:station(0,100,z,False)
    top=z+500
    if med:
        for j,r in enumerate([510,452,380,310]):
            tin("alloy",0,0,top+j*81,r,83)
            loop("glacier",0,0,top+j*81+71,r,8)
        box("onyx",0,-622,top+74,309,72,310,24)
        for w in (69,234):box("glacier",0,-665,top+74,w,21,303-w,6)
    elif hab:
        for a in (-1,1):
            for j in range(10):
                x=a*(32+j*64)
                box("slate",x,0,top+248-j*25,68,1410,36,5)
            box("alloy",a*439,0,580,110,1110,62,9)
    else:
        tin("onyx",0,0,top,147,240)
        for r in range(60,541,60):loop("nickel",0,0,top+240+r*r/1190,r,6)
        for j in range(24):
            a=j*tau/24
            line("gilt",[(r*cos(a),r*sin(a),top+240+r*r/1190) for r in range(0,541,60)],7)
            if j%6==0:rod("nickel",(540*cos(a),540*sin(a),top+485),(0,0,top+755),9)
        tin("amber",0,0,top+713,37,92)

bake_labels(s)
materials={key:bpy.data.materials.new(key) for key in sorted({k for geo in s.groups.values() for k in geo.slots})}
for name,geo in s.groups.items():
    geo.vertices=[(y,-x,z) for x,y,z in geo.vertices]
    obj=make_part("SM_"+name,geo,(0,0,0),collection(name),materials,smooth=True)
    export_part(obj,[],out)
bpy.ops.wm.save_as_mainfile(filepath=str(out/"East.blend"))
