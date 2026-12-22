"""Blender background build. Dimensions in cm, east/north/up in the lodge."""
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
out = here.parents[1] / "Saved/Lodge"
out.mkdir(parents=True, exist_ok=True)
r = Random(904)
s = Station()
g = "SM_Lodge"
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


def surface(m,u,v,fn):
    verts = [fn(i/u,j/v) for j in range(v+1) for i in range(u+1)]
    faces = [(p,p+1,p+u+2,p+u+1) for j in range(v) for i in range(u) for p in [j*(u+1)+i]]
    s.prism(g,m,verts,faces)


def plant(x,y,z,h):
    tin("rust",x,y,z,h*.22,h*.38)
    tin("brass",x,y,z+.32*h,h*.24,h*.05)
    tin("dark",x,y,z+.38*h,h*.2,.6)
    for i in range(13):
        a = i*2.4
        q = h*r.uniform(.22,.68)
        def leaf(u,v):
            w = (u-.5)*h*.21*sin(.03+3.08*v)
            return (x+cos(a)*q*v-sin(a)*w,y+sin(a)*q*v+cos(a)*w,
                    z+h*(.38+.95*v-.74*v*v)+.28*h*v*cos(i)-abs(w)*.4)
        surface("olive" if i%3 else "leaf",2,6,leaf)


def books(x,y,z,n):
    for j in range(n):
        h = r.randrange(19,34)
        box(r.choice(colors),x+j*6,y,z+h/2,5.8,20,h)
        for k in [4,h-6,h-4]:
            box("brass",x+j*6,y-10.1,z+k,4,.4,.9,0)


# Window workbench, weather receiver and desk chair.
box("wood",0,388,94,264,86,4,1.8)
for x in [-111,111]:
    for z in range(17,80,19):
        box("wood",x,347,z,40,6,17,1)
        box("dark",x,343,z,17,2,6)
        box("brass",x,341,z,12,3,2)
box("olive",-56,399,113,58,26,34,3)
box("dark",-56,385,113,53,3,28)
for i in range(9):
    box("brass",-78+i*2.6,383,113,1,2,22,0)
box("warm",-42,383,119,21,1,5)
for x in [-49,-36]:
    rod("zinc",(x,383,108),(x,379,108),4)
rod("steel",(-71,406,128),(-90,404,175),.65)
for i in range(3):
    box("paper",i*4,374,97+i*.55,38,27,.55,.1,i*8)
for i in range(7):
    box("dark",7,367+i*2,98.8,22-i%3*4,.38,.2,0,16)
books(63,405,96,8)
plant(-115,402,96,46)
plant(117,408,96,26)
for x in [-27,27]:
    for y in [273,325]:
        rod("dark",(x,y,6),(x*.82,299+(y-299)*.82,54),3)
    rod("wood",(x,273,52),(x,265,110),3)
for i in range(3):
    box("wood",0,268-i,77+12*i,61,7,10,1)
box("wood",0,299,54,62,57,7,1.4)
box("olive",0,299,60,57,53,7,1.6)

# Folded blackout curtain with a contrasting selvage and tie-back.
rod("brass",(187,116,305),(187,444,305),2)
for j in range(14):
    rod("dark",(187,229+j*16,291),(187,229+j*16,306),1.6)
def drape(u,v):
    return (186+(8+4*v)*sin(86*u)+sin(15*v),441-u*(214-69*sin(v*pi)**2),
            294-279*v+3*cos(32*u)*v)
surface("canvas",108,22,drape)
surface("canvas",108,22,lambda u,v:drape(1-u,v))
for j in (0,1):
    surface("oxblood",108,2,lambda u,v:(drape(u,.9+j*.035+v*.018)[0]-1,*drape(u,.9+j*.035+v*.018)[1:]))
box("wood",305,416,79,129,10,142,2)
for x in range(251,366,18):
    box("wood",x,409,99,16,5,80)
for x in (280,330):
    def pillow(u,v):
        return (x+25*(2*u-1),370+29*(2*v-1),70+21*sqrt(abs(sin(pi*u)*sin(pi*v)))+8*v)
    surface("bone",20,16,pillow)
def quilt(u,v):
    a = 2*u-1
    return (305+64*a,206+136*v+2*sin(27*u),
            79+2*sin(41*u+5*v)+1.3*sin(17*v+11*u)-39*abs(a)**16+4*v)
surface("olive",52,30,quilt)
for j in (0,1,2):
    surface("canvas",52,3,lambda u,v:(*quilt(u,.77+j*.06+v*.03)[:2],quilt(u,.77+j*.06+v*.03)[2]+.5))
surface("oxblood",52,12,lambda u,v:(*quilt(u,.04+v*.26)[:2],quilt(u,.04+v*.26)[2]+2+sin(v*8)))
# Bed canopy, under-shelf reading light and keepsakes.
for x in [201,379]:
    box("wood",x,405,173,11,84,335)
box("wood",290,401,238,181,91,10)
books(221,386,243,13)
box("dark",286,368,230,95,14,6)
box("warm",286,368,226,88,10,3)
plant(348,386,243,51)
for x in [222,340]:
    box("wood",x,173,32,44,56,48,2)
    box("brass",x,144,39,13,3,4)
# Gramophone with grooved platter, tonearm and twin controls.
for t in [11,15,20,25]:
    tin("slate",293,122,131.1,t,.2)
for x in [272,287,302]:
    rod("brass",(x,89,110),(x,85,110),3)
cable("brass",[(322,145,129),(322,145,142),(310,111,136)],1.4)
box("dark",309,111,135,6,8,5)

# Galley shelves, crockery, stove and kettle.
for z in [155,209,263]:
    box("wood",-378,-316,z,48,230,6)
    for y in [-413,-220]:
        rod("steel",(-398,y,z-39),(-359,y,z-3),2)
    for j in range(7):
        h = r.randint(15,36)
        y = -410+j*31
        tin(r.choice(colors),-375,y,z+3,10,h)
        tin("brass",-375,y,z+h+3,11,3)
        box("paper",-365,y,z+h*.5+4,1,12,9)
box("steel",-263,-242,99,92,67,8,2)
tin("dark",-266,-237,103,24,5)
tin("zinc",-266,-237,108,18,27)
tin("brass",-266,-237,135,19,3)
tin("dark",-266,-237,138,5,5)
cable("dark",[(-266,-237+18*cos(i*pi/12),130+28*sin(i*pi/12)) for i in range(13)],2)
rod("steel",(-254,-237,114),(-232,-237,139),5)
for i in range(5):
    tin("bone",-197,-243,94+i*2.4,15,2)
# Reclaimed tabletop, ceramic mug handles, bottles and fruit.
for j in range(-4,5):
    box("wood",-246,-14+j*16,86,2*sqrt(74**2-(abs(j)*16+6)**2),15.8,3)
for x in [-214,-198,-182]:
    tin("bone",x,-20,88,6,15)
    tin("dark",x,-20,103.1,5,.4)
    cable("bone",[(x,-15+6*sin(i*pi/9),96+5*cos(i*pi/9)) for i in range(10)],1)
plant(-263,13,88,53)
tin("brass",-256,-47,88,21,4)
for j in range(6):
    x,y = -256+13*sin(j*1.05),-47+13*cos(j*1.05)
    tin("rust" if j%2 else "oxblood",x,y,92,6,10)
    tin("olive",x,y,102,1,3)
for y in (-126,98):
    tin("wood",-246,y,49,30,8)
    for dx in [-1,1]:
        for dy in [-1,1]:
            rod("steel",(-246+dx*21,y+dy*21,6),(-246+dx*14,y+dy*14,49),2.8)
# Draped herb baskets above the stock cupboard.
box("wood",-259,398,244,228,82,8)
for j in range(3):
    plant(-338+78*j,392,248,45+j*9)
    for k in range(8):
        x = -330+79*j+9*sin(k)
        a = (x,352,248-k*9)
        b = (-330+79*j+9*sin(k+1),352,239-k*9)
        rod("olive",a,b,.85)
        dx = (-1)**k*12
        verts = [a,(x+dx*.6,348,a[2]+1),(x+dx,346,a[2]-10),(x+dx*.3,348,a[2]-9)]
        s.prism(g,"olive" if k%2 else "leaf",verts,[(0,1,2,3),(3,2,1,0)])
for h in [10,66,122,178]:
    box("wood",-259,369,h,218,9,8)
    for x in [-340,-280,-220]:
        box("brass",x,363,h,22,3,7)
        box("paper",x,361,h,16,1,4)
box("dark",-255,359,223,121,6,26)
s.text(g,"bone","GREYLINE  /  04",(-255,355,223),10)
# Patterned woven runner and fringe.
box("oxblood",0,0,7.1,303,406,2)
for side in [-1,1]:
    for i in range(4):
        box("canvas" if i%2 else "olive",side*(145-6*i),0,8.3,4,395,.5,0)
    for i in range(-22,23):
        box("canvas",i*6.4,side*205,7,3,12,1,0)
for j in range(-7,8):
    for x in range(-4,5):
        box("rust" if (j+x)%3 else "olive",x*27,j*25,8.5,14,14,.5,0,45)
# Timber blocking, hanging utility lights and exposed armoured cable.
for y in [-385,-187,14,215,416]:
    for d in [-1,1]:
        s.beam(g,"wood",(0,y,495),(d*393,y,348),15,17)
        s.beam(g,"wood",(d*393,y,249),(d*275,y,361),14,14)
        box("steel",d*376,y,352,44,23,32)
        for x in (-10,10):
            rod("brass",(d*376+x,y-13,353),(d*376+x,y-11,353),2)
for x in [-305,230]:
    cable("dark",[(x,-406+20*i,355-24*abs(sin(i*pi/10))) for i in range(42)],2)
for x,y,z in [(-246,-14,219),(0,346,229),(295,-166,251)]:
    tin("dark",x,y,z+27,1.4,368-z-27)
    tin("brass",x,y,z+20,7,12)
    for i in range(8):
        tin("dark",x,y,z+3*i,27-i*3,3)
    tin("brass",x,y,z,28,2)
    tin("warm",x,y,z-2,25,2)
    tin("warm",x,y,z-7,7,6)
# East wall coat hooks with straps and field packs.
box("wood",393,-295,194,12,205,22)
for i,y in enumerate((-360,-292,-224)):
    rod("brass",(385,y,194),(363,y,194),3)
    cable("dark",[(369,y-10,161),(369,y,196),(369,y+10,161)],3)
    box(colors[i],369,y,126,33,52,78,7)
    box("rust",349,y,105,12,43,31,2)
    for d in [-16,16]:
        box("dark",350,y+d,144,7,6,39)
        box("brass",345,y+d,131,4,9,8)
# Matte prints along the east wall.
for j in range(4):
    y = 43*j-36
    box("cell",381,y,198,1,27,27)
    for k in range(5):
        h = r.randint(8,22)
        box("olive",380,y-10+k*5,185+h/2,1,4,h,0)
# Galley doors, inset oven and pipe behind the stove.
for x in [-343,-199]:
    box("wood",x,-245,47,59,83,83,1)
    box("olive",x,-201,47,56,5,76,1)
    box("wood",x,-197,45,43,4,56)
    box("brass",x,-194,69,26,3,3)
    for h in [22,45,68]:
        box("wood",x+30,-245,h,3,76,21)
        box("brass",x+33,-245,h,3,28,3)
box("steel",-271,-245,47,83,83,85,2)
box("dark",-271,-201,43,71,5,50,2)
box("cell",-271,-197,43,60,3,34,1)
box("brass",-271,-193,68,65,5,4)
for x in [-299,-281,-263,-245]:
    rod("brass",(x,-201,80),(x,-193,80),4)
# Peg rail by the door and framed station rules.
for x in [-119,119]:
    box("wood",x,-446,144,21,19,284)
    box("steel",x,-435,48,23,5,81)
    for h in (19,73,188,256):
        rod("brass",(x,-431,h),(x,-427,h),2)
box("wood",0,-444,279,261,24,22)
box("dark",0,-429,278,137,6,19)
s.text(g,"bone","04   /   QUARTERS",(0,-425,278),10,"back")
# The new galley window ends at z=249. Mount the board above its head,
# still on the interior face of the south wall and below the sloping roof.
board_z = 311
box("wood",-245,-441,board_z,157,13,106,2)
box("canvas",-245,-433,board_z,148,3,96)
for i in range(6):
    x = -291+46*(i%3)
    z = board_z-23+45*(i//3)
    box("paper",x,-429,z,37,2,39)
    for k in range(5):
        box("slate",x,-427,z-10+k*5,24-k%2*5,.7,.9,0)
    rod("rust",(x,-427,z+15),(x,-424,z+15),2)
box("steel",294,88,111,70,4,24)
for i in range(6):
    box("brass",316,85,103+i*3,17,2,1)
# Salvaged straps, latch and corner guards on the record chest.
for x in [265,323]:
    box("dark",x,82,50,7,4,81)
    box("brass",x,79,65,11,4,15)
    box("steel",x,76,66,7,3,8)
for h in [12,87]:
    box("brass",294,81,h,77,4,4)
# A pair of hanging grow pots beneath the west window lintel.
for y in (-165,153):
    plant(-361,y,195,42)
    for q in (-10,10):
        rod("dark",(-361+q,y,200),(-361,y,306),.7)
    rod("steel",(-361,y,306),(-400,y,306),1.7)
bake_labels(s)
geo = s.groups[g]
geo.vertices = [(y,-x,z) for x,y,z in geo.vertices]
materials = {key:bpy.data.materials.new(key) for key in geo.slots}
obj = make_part(g,geo,(0,0,0),collection("Lodge"),materials,smooth=True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/"Lodge.blend"))
export_part(obj,[],out)
