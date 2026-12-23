"""Greyline F-04. Closed, bevelled parts in centimetres around the face centre."""
from math import cos, sin, pi
from mathutils import Vector as V
from portrait import build, form, bead

TAU = 2*pi
X,Y,Z = V((1,0,0)),V((0,1,0)),V((0,0,1))


def casing(label, finish, centre, face, side, profile, thickness, lip=.055):
    """A milled profile. The local rim is recessed behind the outer bevel."""
    up=face.cross(side).normalized()
    steps=[(-thickness,.90),(-thickness*.85,1.),(-lip,1.),(0,.94)]
    rings=[[centre+face*d+k*(side*x+up*y) for x,y in profile] for d,k in steps]
    panel=form(label,finish,rings)
    for p in panel.data.polygons:
        p.use_smooth=False
    return panel


def tube(name,mat,points,width,depth,axis=Z):
    rows=[]
    for j,p in enumerate(points):
        tangent=(points[min(j+1,len(points)-1)]-points[max(j-1,0)]).normalized()
        normal=tangent.cross(axis).normalized()
        vertical=normal.cross(tangent).normalized()
        rows.append([p+vertical*width*cos(a)+normal*depth*sin(a) for a in [i*TAU/8 for i in range(8)]])
    return form(name,mat,rows)


def disk(label,finish,centre,face,across,rings,n=24):
    up=face.cross(across)
    cap=form(label,finish,[[centre+face*h+r*(across*cos(a)+up*sin(a))
                             for a in [TAU*i/n for i in range(n)]] for h,r in rings])
    for p in cap.data.polygons:
        if len(p.vertices)>4:
            p.use_smooth=False
    return cap


def filter_pod(c,normal,side,sign):
    # Twin replaceable filters. One carries a brass service ring, the other
    # a recessed exhaust with a three-spoke retainer.
    vertical=normal.cross(side)
    def layer(label,finish,points,n=24):
        return disk(label,finish,c,normal,side,points,n)
    layer('Valve seat','Rubber',[(-1.19,2.16),(-.3,2.53),(.12,2.49),(.27,2.23)])
    layer('Machined shoulder','Gunmetal',[(.11,2.37),(.26,2.46),(.53,2.46),(.63,2.26)],12)
    layer('Collar witness band','Signal',[(.49,2.32),(.65,2.32),(.79,2.24)])
    layer('Cartridge','Shell',[(.7,2.24),(.88,2.34),(1.36,2.34),(1.57,2.08)],16)
    layer('Rolled rim','Patina' if sign<0 else 'Steel',[(1.39,2.12),(1.62,2.12),(1.72,2.01)])
    layer('Dark mesh','Carbon',[(1.7,1.81),(1.773,1.81)])
    for j in range(16):
        a=(j+.5)*TAU/16
        r=side*cos(a)+vertical*sin(a)
        cross=normal.cross(r)
        casing('Knurled lock','Wax',c+normal*1.143+r*2.354,r,cross,
               [(-.12,-.22),(.12,-.22),(.12,.23),(-.12,.23)],.114,.035)
    for i in range(-4,5):
        y=i*.342
        span=(1.695**2-y*y)**.5
        slant=(side*.866+vertical*.5)
        casing('Grille','Gunmetal',c+normal*1.85+normal.cross(slant)*y,normal,slant,
               [(-span,-.064),(span,-.064),(span,.064),(-span,.064)],.108,.024)
    if sign>0:
        for i in range(3):
            a=TAU*i/3
            r=side*cos(a)+vertical*sin(a)
            casing('Radial guard','Steel',c+normal*1.96+r*.97,normal,r,
                   [(-.77,-.161),(.9,-.092),(.9,.092),(-.77,.161)],.14,.04)
        layer('Valve head','Gunmetal',[(1.85,.57),(2.07,.58),(2.13,.46)],10)
        layer('Seat bolt','Brass',[(2.08,.25),(2.17,.22)],6)
    else:
        for k in (0,1,2):
            angle=.82+k*.218
            r=side*cos(angle)+vertical*sin(angle)
            casing('Index mark','Ivory',c+normal*1.765+r*1.921,normal,r,
                   [(-.105,-.087),(.105,-.087),(.105,.087),(-.105,.087)],.08,.02)


def respirator(origin,webbing_steps=1):
    def strap(route,sign,lift=0,offset=0):
        anchors=[origin+V((x,(y+offset)*sign,z+lift)) for x,y,z in route]
        return [a.lerp(b,k/webbing_steps) for a,b in zip(anchors,anchors[1:])
                for k in range(webbing_steps)]+[anchors[-1]]
    # Each row traces half the cross section from the nasal bridge to
    # the jaw hinge. The rolled lip turns back inside the face for a seal.
    half=[
        [(2.54,.00,.10),(2.40,.81,.05),(1.84,1.82,-1.08),(1.69,3.19,-1.36),
         (1.07,4.59,-1.09),(-.06,5.67,-.80),(-2.32,6.45,-.42),(-4.45,6.88,-1.32)],
        [(3.16,.00,-.02),(2.84,1.03,-.21),(2.17,1.95,-1.35),(1.94,3.38,-1.58),
         (1.25,4.83,-1.34),(.02,5.96,-1.02),(-2.38,6.74,-.63),(-4.61,7.10,-1.57)],
        [(4.63,.00,-2.32),(4.18,1.20,-2.33),(3.18,2.17,-2.72),(2.45,3.81,-2.78),
         (1.60,5.00,-2.58),(.12,6.12,-2.12),(-2.13,6.85,-1.8),(-4.71,7.2,-2.21)],
        [(5.58,.00,-4.47),(5.19,1.50,-4.73),(4.32,2.46,-4.94),(3.07,3.92,-4.36),
         (1.70,5.35,-4.04),(.25,6.25,-3.65),(-2.24,6.82,-3.57),(-4.60,7.05,-3.35)],
        [(5.05,.00,-7.65),(4.85,1.61,-7.59),(4.11,2.68,-7.48),(2.93,3.95,-7.37),
         (1.32,5.43,-6.66),(-.03,6.05,-5.97),(-2.51,6.51,-5.66),(-4.65,6.49,-5.40)],
        [(3.89,.00,-10.11),(3.66,1.51,-10.09),(3.02,2.38,-10),(2.19,3.62,-9.36),
         (.34,4.96,-8.80),(-1.23,5.59,-8.24),(-2.48,5.99,-7.77),(-4.16,5.97,-7.16)],
        [(1.75,.00,-11.73),(1.38,1.41,-11.55),(.63,2.35,-11.31),(-.54,3.54,-10.25),
         (-1.36,4.10,-9.71),(-2.47,4.92,-8.83),(-3.62,5.29,-8.22),(-4.98,5.08,-7.62)]]
    def section(row):
        return [origin+V((x,-y,z)) for x,y,z in reversed(row[1:])]+[origin+V(p) for p in row]
    surface=[section(row) for row in half]
    # Thin backing avoids the long triangles that a cap across the nose would create.
    back=[[p+V((-.26,-.045*(p.y-origin.y),-.07)) for p in row] for row in reversed(surface)]
    shell=surface+back
    cols=len(shell[0])
    quads=[]
    for i in range(len(shell)):
        j=(i+1)%len(shell)
        for s in range(cols-1):
            quads.append((i*cols+s,i*cols+s+1,j*cols+s+1,j*cols+s))
    for k in range(len(surface)-1):
        for f in (0,cols-1):
            quads.append(tuple(i*cols+f for i in (k,k+1,len(shell)-2-k,len(shell)-1-k)))
    body=build('Elastomer facepiece','Shell',[p for row in shell for p in row],quads,'head')
    for p in body.data.polygons:
        p.use_smooth=False
    tube('Nose seal','Rubber',surface[0],.154,.214)
    tube('Rolled upper welt','Gunmetal',surface[1],.11,.097)
    tube('Lower return','Rubber',surface[-1],.21,.21)
    # Deep trapezoid and louvres over the front exhalation valve.
    out=V((1,0,-.204)).normalized()
    up=out.cross(Y)
    c=origin+V((5.31,0,-6.43))
    face=[(-2.24,1.32),(-1.57,2.02),(1.57,2.02),(2.24,1.32),(1.44,-1.89),
          (.81,-2.27),(-.81,-2.27),(-1.44,-1.89)]
    casing('Vent surround','Gunmetal',c+out*.22,out,Y,face,1.69,.145)
    casing('Valve cavity','Carbon',c+out*.28,out,Y,[(x*.862,z*.887) for x,z in face],.41,.08)
    for i in range(6):
        z=1.17-i*.527
        w=1.59-.123*i
        casing('Vent fin','Steel' if i==0 else 'Shell',c+out*.445+up*z,out,Y,
               [(-w,.14),(w,.14),(w-.115,-.046),(0,-.19),(-w+.115,-.046)],.24,.055)
    for s in (-1,1):
        # A diagonal protective cheek moulding ties the seal to the cartridge.
        n=V((.69,.72*s,-.072)).normalized()
        d=Z.cross(n).normalized()
        panel=origin+V((2.48,4.72*s,-3.45))
        casing('Cheek shield','Gunmetal',panel+n*.24,n,d,
               [(s*x,z) for x,z in [(-2.32,-.78),(-2.03,.66),(-.81,1.14),(1.95,1.46),
                                     (2.57,.92),(2.61,-.61),(.3,-1.2)]],.85,.12)
        for i in range(3):
            casing('Inspection bars','Signal' if i==0 else 'Patina',
                   panel+n*.304+d*s*(i*.46+.31),n,d,
                   [(-.165*s,.14),(.121*s,.18),(.441*s,.85),(.151*s,.81)],.108,.016)
        disk('Shield screw','Steel',panel+d*(-1.44*s)+n*.32,n,d,[(0,.14),(.047,.13)],6)
        centre=origin+V((2.25,4.74*s,-6.58))
        normal=V((.618,.783*s,-.083)).normalized()
        filter_pod(centre,normal,Z.cross(normal).normalized(),s)
        # Top strap crosses the temple and passes just above the pinna.
        route=[(-2.15,6.43,-2.66),(-3.19,6.87,-1.67),(-4.31,7.12,-.79),
               (-5.98,7.32,.86),(-7.51,7.71,1.44),(-9.43,7.46,1.8),
               (-12.84,6.81,2.14),(-15.8,4.86,2.3),(-17.65,2.2,2.44),(-17.94,0,2.49)]
        tube('Twill head strap','Wax',strap(route,s),.58,.187)
        tube('Binding thread','Patina',strap(route,s,.235,.122),.041,.045)
        route=[(-2.82,6.15,-5.66),(-4.42,6.53,-5.94),(-7.09,6.22,-5.88),
               (-10.25,6.03,-5.6),(-13.4,4.04,-5.51),(-15.17,0,-5.26)]
        tube('Lower webbing','Wax',strap(route,s),.47,.189)
        p=origin+V((-3.8,s*7.02,-1.40))
        disk('Pivot','Gunmetal',p,Y*s,X,[(0,.88),(.24,.89),(.37,.71)],10)
        disk('Pivot inset','Brass',p,Y*s,X,[(.35,.53),(.41,.52)],8)
        disk('Pin','Carbon',p,Y*s,X,[(.39,.22),(.44,.22)],6)
