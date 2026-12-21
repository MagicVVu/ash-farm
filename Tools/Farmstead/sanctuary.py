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
        box("concrete",x,y,b+h/8,a,a,h/4,24)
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
    pinnacle(x,y,z+h,w*.39,w*1.85)

for d in (-1,1):
    box("concrete",d*2480,4240,1350,601,761,1500,35)
    tower(d*2340,4200,2040,1020,4020)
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
    # Upper galleries on the occupied eastern pods and western repair shed.
for y in (-450,-2460,-4540,-912):
    x=-3030 if y==-912 else 3070
    z=730 if x<0 else 546
    box("steel",x,y,z,792,800,49,6)
    box("concrete",x,y,z+210,723,725,404,13)
    for d in (-1,1):
        for i in range(-2,3):
            box("dark",x+d*368,y+i*126,z+228,28,106,261)
            box("amber",x+d*387,y+i*126,z+228,13,69,214)
            for j in range(6):
                box("steel",x+d*399,y+i*126,z+148+j*33,12,89,6)
        for q in (-1,1):
            box("bone",x+d*358,y+q*358,z+209,77,77,438,6)
            pinnacle(x+d*358,y+q*358,z+438,61,327)
        s.box(g,"slate",(x+d*196,y,z+550),(487,827,48),bevel=5,rot=(0,d*33,0))
        for j in range(-3,4):
            beam("zinc",(x+d*410,y+j*125,z+435),(x,y+j*125,z+705),11)
    for i in range(-1,2): lancet(x+i*202,y-379,z+45,166,342)
    box("bone",x,y,z+405,795,798,35)
    for i in range(7):box("steel",x,y-368,z+434+i*35,700-i*94,40,36)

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

body=spline([(3550,3340,2010,9),(4120,3600,3020,115),(3350,4140,3900,224),(500,4960,3310,285),(-3120,4920,2970,350),(-4090,3910,4230,401),(-3390,3390,4970,456),(-1240,4370,5520,609),(0,4840,6220,1050),(320,4580,7200,765),(330,4210,8180,587),(-10,3830,8930,479),(-437,3380,9510,461)],8)
sweep("crimson",body,32)
for i in range(3,len(body)-2,2):
    p=V(body[i][:3])
    t=(V(body[i+1][:3])-V(body[i-1][:3])).normalized()
    u=t.cross(V((0,-1,0))).normalized()
    v=u.cross(t).normalized()
    R=body[i][3]
    for j in range(-9,9):
        a=(j+(i%4)*.25)*tau/18
        N=v*cos(a)+u*sin(a)
        B=t.cross(N)
        base=p+N*R*1.016
        w=R*.216
        h=max(R*.32,(V(body[i+1][:3])-V(body[i-1][:3])).length*.61)
        vs=[base+t*h,base+B*w,base-t*h*1.46+N*w*.56,base-B*w,base+N*w*.55,base-N*w]
        mat="ivory" if i>58 and abs(j)<=3 else ("scarlet" if (j+i)%3 else "crimson")
        skin(mat,vs,[((k+1)%4,k,4) for k in range(4)]+[(k,(k+1)%4,5) for k in range(4)])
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
                p.y+=sin(a*5*pi)*77*t
                if i==18:
                    p.z+=(-133 if k%2 else 66)*sin(a*pi)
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
    return (-410+.72*x-.694*y,3390-.694*x-.72*y,9510+z+.09*y)
def horn(m,pts,flat=1):
    sweep(m,spline([(*H(*p[:3]),p[3]) for p in pts],4),14,flat)
horn("crimson",[(0,-453,-67,281),(0,0,71,558),(0,411,98,502),(0,848,33,308),(0,1271,35,266),(0,1451,32,129)],.78)
horn("ivory",[(0,12,-239,374),(0,432,-337,354),(0,882,-426,246),(0,1242,-398,182),(0,1372,-345,62)],.45)
horn("oxblood",[(0,354,-211,327),(0,651,-215,243),(0,1126,-240,125)],.39)
for d in (-1,1):
    def side(m,pts,flat=1):
        horn(m,[(x*d,y,z,w) for x,y,z,w in pts],flat)
    side("horn",[(297,41,302,213),(582,-441,596,151),(760,-1068,829,93),(869,-1489,1232,2)])
    side("scarlet",[(275,83,299,193),(481,-271,519,146),(615,-579,686,3)])
    side("dark",[(409,391,142,127),(411,566,151,119),(358,741,148,38)])
    side("signal",[(505,405,185,14),(513,531,137,63),(428,695,127,5)],.7)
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
    horn("brass",[(d*176,1155,14,28),(d*540,1380,128,19),(d*896,1260,79,13),(d*1200,820,-160,8),(d*1340,611,6,2)])
    for i in range(6):
        horn("ivory",[(d*(231+i*23),1100-i*114,-90,61),(d*(249+i*24),1061-i*114,-152,45),(d*(254+i*24),1051-i*114,-209,3)])
    for i in range(10):
        x=d*(61+i*25)
        horn("scarlet",[(x,990-i*89,192+i*20,69),(x+d*52,878-i*87,278+i*24,54),(x+d*100,751-i*87,311+i*24,2)])


bake_labels(s)
materials={key:bpy.data.materials.new(key) for key in sorted({k for geo in s.groups.values() for k in geo.slots})}
for name,geo in s.groups.items():
    geo.vertices=[(y,-x,z) for x,y,z in geo.vertices]
    obj=make_part("SM_"+name,geo,(0,0,0),collection(name),materials,smooth=True)
    export_part(obj,[],out)
bpy.ops.wm.save_as_mainfile(filepath=str(out/"Sanctuary.blend"))
