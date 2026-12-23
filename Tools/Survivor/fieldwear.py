"""Greyline field jacket, utility belt and madder scarf, fitted to the Manny rig."""
from math import asin, cos, exp, pi, sin
import bpy
from mathutils import Vector as V
from portrait import form, strand
from tailor import TAU, X, Y, Z, _Cut, _crease, _ease, _ring, _rounded

palette = dict(Jacket='394c4e', Pants='383b37', Leather='593521', Rubber='252325',
               Strap='3b372f', Canvas='8a765b', Steel='968f82', Brass='b17637', Orange='da5919',
               Scarf='713726', ScarfHem='a45f35', Wax='292929', Shell='344043', Carbon='121518',
               Gunmetal='4c5659', Ivory='d7c5a2', Patina='847051', Signal='d8661b')


def scarf(bones):
    centre=bones['neck_01']
    rows=[]
    # Vary both drape height and wavelength around the neck. The opening
    # rolls over itself, making the edge readable under the chin.
    for j in range(46):
        t=j/45
        row=[]
        for k in range(80):
            a=k/80*TAU
            bias=sin(2*a+t*2.48)+.81*sin(a-6*t)
            v=TAU*(2.44*t+.23*bias+.109*sin(a*4+3*t))
            r=15.87-7.12*t+.58*sin(a*3)+.53*sin(2*a+t)+.18*sin(7*a-1.86*t)
            r+=.72*sin(v)+.24*sin(2*v+.8)+.39*sin(10*a-5*t)*sin(pi*t)
            z=-.69+6.02*t-(1-t*.713)*max(0,cos(a+.37))**4*8.21
            z+=.91*bias+1.58*sin(a-.27)+.21*cos(v)+.26*sin(a*8+4*t)
            # Keep the upper fold below the hard edge of the moving chin plate.
            z-=3.9*t*max(0,cos(a))**2
            # The shoulders rise under the wrap in the unarmed stance.
            z+=2.9*(1-t)*sin(a)**2
            row.append(centre+V((r*cos(a)+1.15+2.37*t+2.79*(1-t)**2*max(cos(a),0),1.02*r*sin(a),z)))
        rows.append(row)
    # Roll the cloth into the collar instead of spanning the neck with a cap.
    rows.extend([[centre+V((.59*d.x,.64*d.y,d.z-.81)) for d in (p-centre for p in row)] for row in (rows[-1],rows[0])])
    wrap=form('Wild madder linen','Scarf',rows,'neck_01',loop=True)
    wrap.data.materials.append(bpy.data.materials.get('ScarfHem') or bpy.data.materials.new('ScarfHem'))
    for f in wrap.data.polygons:
        if f.index//80 in (0,3,38,44):
            f.material_index=1
    for k in range(2):
        strand('Tail','Scarf',[centre+V(p) for p in
               [(-7,-6,3),(-15,-9,1),(-14,-14,-8),(-18,-9-6*k,-16+5*k)]],
               2.94,.64,(1,0,0),'spine_05',9,8)


def _pouch(c, anchor, n, up, w, h, depth, fabric='Canvas', twin=False):
    """Foldover canvas pocket with two gussets, flap, keeper and stud."""
    side = up.cross(n).normalized()
    up = n.cross(side)
    def pt(x, y, z):
        return anchor+n*x+side*y+up*z
    c.pad(pt(depth*.35,0,0),n,up,(w,h,depth*1.3),fabric,min(1.1,depth*.32))
    for y in (-1,1):
        c.piping([pt(x,w*y*.45,z*h) for x,z in
                  ((0,-.37),(depth*.77,-.38),(depth*.9,-.27),(depth*.9,.33))], .145, 'Leather')
    c.pad(pt(.78*depth,0,h*.29), n, up, (w*1.035, h*.43, .58*depth+.62), fabric, .52)
    c.piping([pt(depth*1.07+.19,w*t,.095*h+.97*abs(t)) for t in (-.42,-.35,-.17,0,.17,.35,.42)], .125,'Strap')
    for off in ((-.26,.26) if twin else (0,)):
        c.pad(pt(depth*1.04+.25, w*off, .066*h),n,up,(min(2.2,.3*w),.46*h,.8),'Leather')
        c.stud(pt(depth*1.04+.67,w*off,-.067*h),n,.41,'Brass')


def _boot(bones, suf):
    foot = bones['foot'+suf]
    toe = bones['ball'+suf]
    forward = (toe-foot).to_2d().normalized().to_3d()
    side = Z.cross(forward)
    origin = V((foot.x,foot.y,0))
    end = max(19.7, min((toe-foot).xy.length+5.3, 22.4))
    c = _Cut('Greyline_Ranger'+suf, 'foot'+suf)

    def at(x,y,z):
        return origin + x*forward + y*side + z*Z

    # Hiking boot last. Ball flares out at the forefoot. The toe box and
    # rubber rand rise together, with a hard wearing separate heel block.
    def sole(z, width, length):
        row = []
        for i in range(24):
            a = TAU*i/24
            t = _rounded(cos(a),.63)
            row.append(at((end-8)*.5+length*(end+8)*.5*t,
                          _rounded(sin(a),.7)*width*(.95+.09*sin(3.8*t-.18)),
                          z+1.4*max(0,t-.43)**2))
        return row
    c.loft([sole(*s) for s in ((.9,5.95,.965),(1.18,6.45,1),(3.5,6.62,1.01),
                                (3.78,6.4,1),(4.22,6.46,1.005),(4.65,6.05,.975))],
           ['Rubber','Rubber','Leather','Strap','Rubber'])
    for x,w in [(-6,7),(-3.6,10.6),(-1.2,10.2),(5,10),(7.5,11.6),(10,12.4),
                (12.5,12.8),(15,11.5),(17.5,8.7)]:
        c.pad(at(x,0,.83), -Z, forward, (w,1.86,1.43), 'Rubber', .25)
    c.loft([sole(4.28,6,.95), sole(5.1,6.11,.964), sole(6.54,5.76,.96),
            sole(7.48,5.45,.93), sole(8.48,4.8,.85), sole(8.83,3.88,.72)],
           ['Rubber','Leather','Leather','Leather','Leather'])
    # Edge rand, heel pull and stitched toe cap.
    for s in (-1,1):
        c.piping([at(x,s*y,z) for x,y,z in
                  ((14.5,4.8,5.66),(13.8,4.12,7.62),(13.27,2.44,8.63),(13,0,8.95))],.175,'Strap',5)
    welt = sole(4.15,6.51,1.012)
    _stitch(c,lambda k:welt[int(k*24)%24].lerp(
        welt[(int(k*24)+1)%24],k*24-int(k*24)),48,'Canvas',.086)
    # Contoured vamp into curved ankle cuffs.
    c.loft([_ring(at(x,0,z),forward,side,rx,ry,20,.82)
            for z,x,rx,ry in ((5,-.15,6.89,5.14),(7,2.75,10.33,5.51),
                              (9.2,1.86,9.5,5.45),(12,.32,7.41,5.25),
                              (16.8,-.44,6.46,5.28),(19.5,-.6,6.53,5.61),
                              (20.3,-.65,6.35,5.62),(21,-.7,5.1,4.7))],
           ['Leather','Leather','Leather','Leather','Leather','Strap','Strap'])
    for z in (13.4,16.65,20.1):
        c.loft([_ring(at(-.51,0,z+dz),forward,side,rx,ry,18,.76)
                for dz,rx,ry in ((-.72,6.56,5.4),(-.4,6.9,5.86),(.4,6.9,5.8),(.73,6.5,5.5))],
               'Rubber' if z>19 else 'Leather')
    c.pad(at(-7.14,0,16), -forward,Z,(2.06,11.4,.89),'Strap')
    c.pad(at(-7.42,0,18), -forward,Z,(2.12,1.14,.73),'Canvas')
    c.piping([at(-7.32,-1.24,16.78),at(-7.63,-1.02,20.6),at(-7.9,-.87,22.14),
              at(-7.9,.87,22.14),at(-7.63,1.02,20.6),at(-7.32,1.24,16.78)],.31,'Leather')
    # Eyelets follow the two sloping sides of the instep.
    lace = [(10.9,8.95),(9.28,10.35),(7.32,11.95),(6.37,13.78),(6.04,15.85),(6.04,18)]
    for s in (-1,1):
        c.piping([at(x-.21,3.3*s,z) for x,z in lace],.69,'Strap',8)
        for i,(x,z) in enumerate(lace):
            p = at(x,3.14*s,z)
            c.stud(p,(forward+Z*.6).normalized(),.48,'Brass')
            if i:
                x0,z0 = lace[i-1]
                c.piping([p,at(.5*(x+x0)+.55,0,(z+z0)*.5+.28),at(x0,-3.14*s,z0)],.19,'Rubber',5)
    c.finish()


def _leg(bones, suf, sign):
    c = _Cut('Greyline_Trousers'+suf)
    hip, knee, foot = (bones[n+suf] for n in ('thigh','calf','foot'))
    high = hip.z
    bend = knee.z
    stance = (hip-foot).normalized()
    # Inset seam at the crotch, double layer over each kneecap and loose
    # cloth gathering where the trouser leg tucks into the boot.
    profile = [
        (16,5,4.6,0),(19,5.2,4.9,0),(20.8,5.63,5.12,0),
        (22,7.32,6.23,0),(24.6,6.68,6.15,-.25),(31,7.31,6.5,-.88),
        (bend-12,8,6.89,-.95),(bend-7,7.3,6.73,-.36),(bend-1,7.44,6.73,.24),
        (bend+5,7.83,6.93,.03),(bend+12,8.9,7.86,.05),
        (high-20,10.04,8.48,.18),(high-8,11.42,9.37,-.12),
        (high-3,11.9,9.8,-.3),(high+4,11.42,9.66,-.69),(high+9,10.08,8.88,-.8)]
    creases = [(22.7,sign,.73,1.43,1.2),(26,2,1.42,.96,1.05),(28.7,-sign,-2.75,.8,1.27),
               (bend-9,1.4,2.24,1.03,1.4),(bend-5,.25,2.27,1.1,1.27),
               (bend+3,-2,2.4,.73,1.25),(bend+8,sign,2.83,1.24,1.33),
               (bend+12,-.3,-2.28,.82,1.5),(high-14,sign,-3.43,.9,1.63),
               (high-9,sign,.93,1.24,1.34),(high-4,0,2.47,.8,1.41)]

    def center(z):
        a,b = (foot,knee) if z<bend else (knee,hip)
        return a.lerp(b,(z-a.z)/(b.z-a.z))

    def cloth(a,z,pad=0):
        rx,ry,cx = _ease(profile,z)
        r = _crease(a,z,creases)+.16*sin(4*a+z*.17)+.12*cos(7*a-.06*z)+pad
        p = center(z) + V((cx+cos(a)*(rx+r),sin(a)*(ry+r),0))
        # Blend the two round thigh sections into the ellipse under the
        # duster, before they reach the belted waist.
        seat = bones['pelvis'] + V((-.88,0,z-bones['pelvis'].z))
        q = p-seat
        radius = ((q.x/10.62)**2 + (q.y/16.29)**2)**.5
        t = min(1,max(0,(z-high+21)/10))
        return p.lerp(seat+q/max(1,radius),t)

    levels = [16,19,20.8]+[21.7+i*1.16 for i in range(int((high+9-21.7)/1.16))]
    c.loft([[cloth(i*TAU/20,z) for i in range(20)] for z in levels], 'Pants')
    # Flat felled outer seam in two passes. Its interruption by a cargo pocket
    # is intentional. The lower leg remains soft when the knee folds.
    for off in (-.06,.06):
        c.piping([cloth(sign*(pi*.5+off),z,.026) for z in levels[3:-4]],.124,'Strap',5)
    _panel(c,lambda t,a,d: cloth(a*.95,bend+8.6*t+1.34*abs(a)**2,d),
           14,12,.48,'Strap')
    for h in (-.8,.61,.81):
        c.piping([cloth(a*.9,bend+8.6*h+1.34*a*a,.54)
                  for a in [i/8 for i in range(-8,9)]],.113,'Pants')
    # Patch knees with replaceable lower panels. Keep the patella flexible.
    for s in (-1,1):
        _stitch(c,lambda k:cloth(s*.78,bend-5.34+k*10.61,.61),12,'Canvas',.086)
        c.stud(cloth(s*.69,bend+4.63,.52),V((.78,s*.625,0)).normalized(),.36,'Brass')
    _stitch(c,lambda k:cloth(sign*1.44,26+k*14,.17),16,'Canvas',.086,(5,7))
    outer = V((.15,sign,0)).normalized()
    h = bend + (19 if sign==1 else 22)
    anchor = center(h)+outer*7.52
    _pouch(c,anchor,outer,stance,14,14.3,3.74,'Pants',True)
    # Two keeper straps on the map leg. Only one side is strapped down.
    if sign == 1:
        for z in (h-4.5,h+4.72):
            c.loft([[cloth(i*TAU/24,z+dh,r) for i in range(24)]
                    for dh,r in ((-1.38,.01),(-1.17,.37),(.97,.37),(1.23,.02))], 'Leather',False)
    c.finish()


def _panel(c, surface, n, m, depth, mat):
    """Bias cut patch. surface(height, width, offset) takes -1..1 inputs."""
    rows = []
    for j in range(m+1):
        h = 2*j/m-1
        width = 1-.15*abs(h)**6
        row = [surface(h, width*(2*i/n-1), depth*(1-.31*abs(h)**8)) for i in range(n+1)]
        row += [surface(h,width*(2*i/n-1),-.27) for i in reversed(range(n+1))]
        rows.append(row)
    c.loft(rows,mat)


def _sleeve(bones, suf, sign):
    shoulder, elbow, hand = (bones[n+suf] for n in ('upperarm','lowerarm','hand'))
    fore = (elbow-hand).normalized()
    upper = (shoulder-elbow).normalized()
    bend = (elbow-hand).length
    h = bend + (shoulder-elbow).length
    c = _Cut('Greyline_Raglan'+suf)
    shape = [(-1.7,4.05,3.94),(-.9,4.33,4.07),(3.3,4.71,4.5),(4.5,5.11,4.9),
             (6.1,5.9,5.52),(9,5.51,5.38),(bend-12,6.52,6.26),
             (bend-6,6.97,6.59),(bend,6.22,6.01),(bend+6,6.89,6.63),
             (bend+13,7.34,6.92),(h-8,7.92,7.66),(h-2,8.75,8.24),
             (h+2.65,8.34,7.84),(h+5.41,6.53,6.78),(h+7.2,4.4,4.6),(h+8,2.25,2.56)]
    folds = [(6.3,.51,1.72,1.05,1),(9.1,1.32*sign,2,1.1,1.3),
             (13,1.34,-2.87,.85,1.42),(bend-8,sign,2.56,.68,1.25),
             (bend-4,sign,2.25,1.14,1.04),(bend,0,-1.25,.86,1.2),
             (bend+3,1.43,1.25,1.27,1.18),(bend+7.6,-.12,-2.28,.76,1.61),
             (bend+14,-.7,2.3,.72,1.63),(h-6,.75,-2.6,.48,1.25)]

    def cloth(a,t,pad=0):
        center = hand+fore*t if t < bend else elbow+upper*(t-bend)
        if t>h:
            center -= Y*(sign*(t-h)*.18)
        axis = fore.lerp(upper,max(0,min(1,.5+(t-bend)/20))).normalized()
        v = axis.cross(X).normalized()
        u = v.cross(axis)
        rx,ry = _ease(shape,t)
        r = min(1,max(0,(t-3)/2))*(_crease(a,t,folds)+.18*sin(5*a+t*.13)+.08*sin(9*a-t*.21))+pad
        return center+u*((rx+r)*cos(a))+v*((ry+r)*sin(a))

    levels = [-1.7,-.9,1.22,3.25,4.3]+[5.26+i*1.01 for i in range(int((h+.1-5)/1.01))]
    levels += [h+.5,h+2.65,h+4.4,h+5.41,h+6.43,h+7.2,h+8]
    c.loft([[cloth(i*TAU/22,t) for i in range(22)] for t in levels],'Jacket')
    # Bar-tack seams and a leather cuff tab adjust the jacket over gloves.
    for angle in (sign*.41,sign*2.8):
        c.piping([cloth(angle,t,.137) for t in levels[4:-10]],.098,'Strap',5)
    for t0 in (6.4,16.3):
        _stitch(c,lambda k:cloth(sign*2.74,t0+7.6*k,.14),9,'Canvas',.078)
    cuff_angle = 1.05*sign
    p = cloth(cuff_angle,.94,.66)
    n = (p-hand-fore*.94).normalized()
    c.pad(p,n,fore,(5.3,2.31,.63),'Leather')
    c.stud(p+n*.36+fore.cross(n)*1.26,n,.51,'Brass')
    if sign<0:
        # Wrist compass sits above the glove and turns with the forearm.
        locus = cloth(-1.47,6.67,.51)
        normal = (locus-hand-fore*6.67).normalized()
        arc = fore.cross(normal).normalized()
        c.loft([[cloth(i*TAU/20,6.67+h,r) for i in range(20)]
                for h,r in ((-1.39,-.15),(-1.09,.41),(1.07,.41),(1.32,-.11))],
               'Leather',False)
        c.loft([_ring(locus+normal*h,arc,fore,r,r,20) for h,r in
                ((-.67,2.56),(.53,2.66),(.86,2.43),(1.13,2.48),(1.23,2.21),(1.14,2.02))],
               ['Rubber','Gunmetal','Brass','Gunmetal','Carbon'])
        for i in range(8):
            a = TAU*i/8
            direction = arc*cos(a)+fore*sin(a)
            c.piping([locus+normal*1.22+direction*r for r in (1.53,1.86)],.079,'Ivory',5)
        for s,mat in ((-1,'Signal'),(1,'Steel')):
            c.piping([locus+normal*1.26, locus+normal*1.26+(fore-.39*arc)*s*1.43],.149,mat,5)
        c.stud(locus+normal*1.33,normal,.23,'Brass')
    # Woven, tabbed cuffs and seam running down the inside of each arm.
    c.loft([[cloth(i*TAU/22,t,d) for i in range(22)]
            for t,d in ((-1.44,-.04),(-1.08,.42),(-.36,.4),(2.12,.53),(3.25,.32),(3.8,-.16))],
           ['Strap','Leather','Strap','Leather','Strap'],False)
    for a in (-sign*1.12,-sign*1.18):
        c.piping([cloth(a,t,.11) for t in levels[4:-10]],.089,'Strap',5)
    _panel(c,lambda u,v,d: cloth(pi+v*.99,bend+u*9,d),10,13,.39,'Pants')
    _panel(c,lambda u,v,d: cloth(sign*1.64+v*1.3,h-3.56+u*7.93,d),13,12,.45,'Strap')
    for side in (-1,1):
        c.piping([cloth(sign*1.64+side*(1.28-.16*t**6),h-3.56+t*7.93,.48)
                  for t in (k/6 for k in range(-6,7))],.126,'Leather')
        _stitch(c,lambda t:cloth(sign*1.64+side*1.1,h-10.4+t*13,.54),16,
                'Canvas',.079,(3,12))
    # A patched utility sleeve with a small folded rescue tab on the left.
    if sign < 0:
        n = upper.cross(X).normalized()*sign
        p = cloth(-1.57,h-14)
        c.pad(p,n,upper,(10.7,13.45,2.95),'Jacket',.94)
        c.pad(p+upper*4.65+n*1.23,n,upper,(10.58,4.51,1.5),'Leather',.61)
        _unit_patch(c,p+n*1.71-upper*1.23,n,upper)
        _stitch(c,lambda t:p+n*2.01+upper*5.58+X*(8*t-4),10,'Canvas')
        c.stud(p+upper*3.72+n*2.03,n,.42,'Brass')
    else:
        for t,width,mat in ((h-13.96,1.4,'Orange'),(h-16.31,.48,'Canvas')):
            c.loft([[cloth(i*TAU/22,t+u*width,d) for i in range(22)]
                    for u,d in ((-1,-.1),(-.82,.33),(.82,.34),(1,-.1))],mat,False)
        # Three pairs of stalks, cut from tan cloth, mark the seed crew.
        def patch(a,t):
            return cloth(1.64+a,h-5.15+t,1.01)
        _panel(c,lambda t,a,d:cloth(1.64+.61*a,h-5.15+t*5.3,d+.43),
               9,6,.36,'Jacket')
        c.piping([cloth(1.64+.53*cos(a),h-5.15+4.76*sin(a),.96)
                  for a in (i*TAU/28 for i in range(29))],.166,'Orange')
        c.piping([patch(0,t) for t in (-3.91,-2,.3,2,3.64)],.18,'Canvas')
        for t in (-2.85,-.78,1.29):
            for s in (-1,1):
                c.piping([patch(.005*s,t),patch(.17*s,t+.69),patch(.32*s,t+1.81)],.28,'Canvas')
    c.finish()



def _stitch(c, curve, count, material='Canvas', radius=.079, skip=()):
    """Short, broken lockstitches. The interruptions follow worn spots."""
    for i in range(count):
        if i in skip:
            continue
        c.piping([curve((i+.08)/count),curve((i+.73)/count)],radius,material,4)


def _radio(body, chest):
    # Use a rigid carrier on the upper spine so the dial, whip and speaker
    # stay concentric when the belt and shirt are driven by separate joints.
    c = _Cut('Greyline_FieldReceiver','spine_05')
    n = V((.92,-.37,-.05)).normalized()
    u = Z.cross(n).normalized()
    v = n.cross(u)
    anchor = body(-.55,chest-14.18,2.46)
    def pt(x,z,d):
        return anchor+u*x+v*z+n*d
    def block(x,z,d,w,h,thick,mat):
        c.pad(pt(x,z,d),n,v,(w,h,thick),mat,.29)
    block(0,-1,-2.08,9.7,14.7,3.38,'Strap')
    block(0,0,.02,7.43,15.1,4.35,'Rubber')
    block(0,1.7,2,6.7,10.14,.87,'Gunmetal')
    block(0,4.21,2.38,5.27,2.62,.59,'Carbon')
    block(0,4.21,2.73,4.36,1.61,.16,'Patina')
    for i in range(5):
        c.piping([pt(-1.6+i*.45,3.69,2.84),pt(-1.6+i*.45,3.91+i*.15,2.84)],.092,'Rubber',5)
    c.stud(pt(1.28,4.22,2.83),n,.38,'Orange')
    for i in range(5):
        block(0,2.08-i*.61,2.48,5.4,.34,.29,'Carbon')
    for s in (-1,1):
        c.stud(pt(s*2.77,6.11,2.47),n,.22,'Steel')
    # Silenced key and rubber antenna ferrule on the outboard side.
    c.pad(pt(-3.63,3.59,.27),-u,v,(2.23,3.5,.71),'Signal')
    for x,r in ((-2.14,.77),(.38,.69),(2.37,.75)):
        c.loft([_ring(pt(x,z,.23),n,u,r*mul,r*mul,10)
                for z,mul in ((7.01,.91),(7.81,.98),(7.95,1.08),(8.97,1.08),(9.1,.89))],
               ['Gunmetal','Brass','Rubber','Rubber'])
    c.piping([pt(-2.14,9.06,.23),pt(-2.21,11,.12),pt(-2.81,15.81,-.46),
              pt(-3.37,20.11,-1.23)],.31,'Carbon',8)
    c.piping([pt(-3.28,19.44,-1.1),pt(-3.4,20.37,-1.26)],.36,'Brass',8)
    # A sewn radio sling, lanyard and snap retain the handset.
    block(0,-5.14,.14,8.64,6.49,5.46,'Jacket')
    block(0,-2.63,2.81,8.79,1.23,.39,'Leather')
    block(-1.75,-5.16,3.14,1.92,5.49,.66,'Strap')
    c.piping([pt(-1.71,-3,3.08),pt(-3.58,-1.45,2.74),pt(-4.12,6.48,1.82),
              pt(-3.1,7.82,1.12),pt(-2.24,7.61,-.06)],.16,'Leather')
    c.stud(pt(-1.75,-4.49,3.53),n,.5,'Brass')
    _stitch(c,lambda t:pt(-4+8*t,-7.38,2.93),10,'Canvas',.083)
    c.finish()


def _unit_patch(c, p, n, up):
    # Raised number tabs. Develop the type in the arm's own tangent frame.
    across = up.cross(n).normalized()
    def face(x,y):
        # Actor-local +Y is the wearer's right. Reverse the glyph in Blender
        # so the unit number reads correctly from outside in Unreal.
        return p-across*x+up*y
    c.pad(p-n*.12,n,up,(8.16,5.33,.56),'Canvas',.15)
    c.pad(p+n*.13,n,up,(7.87,4.93,.49),'Carbon',.13)
    def mark(points):
        c.piping([face(x,y)+n*.46 for x,y in points],.275,'Ivory',6)
    mark([(-2.89,1.22),(-2.55,1.56),(-1.13,1.56),(-.79,1.22),(-.79,-1.22),
          (-1.13,-1.56),(-2.55,-1.56),(-2.89,-1.22),(-2.89,1.22)])
    mark([(1.87,1.68),(.44,-.42),(3.18,-.42)])
    mark([(2.43,1.6),(2.43,-1.71)])
    c.piping([face(-3.14,-2.01)+n*.42,face(3.14,-2.01)+n*.42],.093,'Orange',5)

def _jacket(bones):
    hip, neck = bones['pelvis'], bones['neck_01']
    shoulder = (bones['upperarm_r']+bones['upperarm_l'])*.5
    chest = shoulder.z-hip.z
    shoulder_span = abs(bones['upperarm_r'].y-bones['upperarm_l'].y)*.5
    c = _Cut('Greyline_Duster')
    # The coat falls farther over the seat than at the fly. A separate
    # flexible seat closes the gap when the trouser legs swing apart.
    c.loft([_ring(hip+V((x,0,z)),X,Y,rx,ry,24,.9) for z,x,rx,ry in
            ((-10,-1,6.1,10.4),(-7,-1.1,9.1,15.86),(-1,-.75,10.27,16.34),
             (5,-.55,9.9,15.78),(9,-.48,9.8,15.3))],'Pants')
    span = max(18.95, min(21.6, shoulder_span+1.63))
    shape = [(-11,13.96,20.67,-.91),(-9.6,14.18,20.91,-.92),
             (-4.2,13.9,20.33,-.8),(1.4,13.09,18.81,-.33),(5,12.17,17.88,-.15),
             (9,12.84,17.82,0),(12,13.1,18.61,-.33),
             (17,12.47,17.9,-.59),(chest-21,12.76,18.27,-.74),
             (chest-13.3,13.77,20.31,-.3),(chest-6,14.41,span+.51,.11),
             (chest-1.3,13.46,span,.06),(chest+2.5,12.12,span-.48,-.25),
             (chest+5.16,10.94,span-1.48,-.49),(chest+7.14,9.4,span-4.61,-.74),
             (chest+8.69,8.16,11.64,-.83),(chest+9.72,7.12,8.8,-.91)]
    high = shape[-1][0]
    creases = [(-5,-.1,2.7,.36,1.4),(-.65,1.56,2,.76,.91),
               (9,2.12,2.23,1.1,1.28),(11.7,.62,-2.94,1.02,1.36),
               (15,.44,-3.8,1.13,1.75),(20,2.22,3.77,.75,1.54),
               (chest-17,2.61,-4.17,.73,1.81),(chest-10,-1.53,4.68,.68,1.82),
               (chest-6,2.51,-3.81,.58,1.62),(chest+1,.73,2.72,.42,1.51)]

    def body(a,z,d=0):
        rx,ry,offset = _ease(shape,z)
        lines = .34*cos(5*a+.07*z)+.21*sin(9*a+.04*z)+.11*cos(13*a+.19*z)
        lines += .38*sin(7*a+.75+z*.5)*exp(-.015*(z-15)**2)
        r = lines+_crease(a,z,creases)+d
        lift = max(0,min(1,-z/10.9))*(3.72*cos(a)+1.14*sin(3*a)+.84*cos(5*a+.61))
        # A shallow lumbar curve and generous shoulder blades keep the shell
        # close to the spine when the character leans over a vehicle.
        x = hip.x+(shoulder.x-hip.x)*max(0,min(1,z/chest))
        return V((x+offset+(rx+r)*cos(a),hip.y+(ry+r)*sin(a),hip.z+z+lift))

    levels = [-11,-10.67,-9.44,-7.1,-4.2,-2]+[i*1.03-.9 for i in range(int((high-.5)/1.03))]
    levels += [high-1.13,high]
    c.loft([[body(TAU*i/40,z) for i in range(40)] for z in levels],'Jacket')
    c.loft([[body(TAU*i/40,z,d) for i in range(40)]
            for z,d in ((-11,-.22),(-10.91,.24),(-10.12,.31),(-9.65,-.13))],'Leather',False)
    for s in (1,-1):
        for a in [1.34,2.41]:
            c.piping([body(s*a,z,.093) for z in levels[2:] if z<chest-3],.139,'Strap')
    for a in (-2.37,2.37):
        _stitch(c,lambda k:body(a,9+k*29,.19),35,'Canvas',.082,(4,19,23))
    # Felt stand collar. Scarf and skin nest in this turned-over rim.
    c.loft([_ring(neck+V((x,0,z)),X,Y,rx,ry,28,.91) for z,x,rx,ry in
            ((-7.6,-.53,10.61,12),(-2.9,0,10.53,11.67),(.6,0,9.27,10.22),
             (1.42,.16,9.44,10.36),(1.86,.19,8.66,9.4))],
           ['Jacket','Jacket','Leather','Strap'])
    # Storm flap, rolled piping and two exposed press studs at the sternum.
    for a,r,mat in ((-.054,.32,'Leather'),(.043,.18,'Strap'),(0,.18,'Brass')):
        c.piping([body(a,z,.34+.66*min(1,max(0,(z-chest+11)/2)))
                  for z in levels[1:] if z<=high-1.13],r,mat)
    for z in (15,chest-14,chest+1):
        p = body(-.018,z,1.06 if z>chest-8 else .29)
        c.pad(p,X,Z,(4.11,1.72,.84),'Leather')
        c.stud(p+X*.55+Y*.94,X,.44,'Brass')

    # Separate raglan rain yokes, bound at their lower edges.
    for back in (False,True):
        def yoke(t,v,d):
            alpha = v*(1.095-.12*t)
            z = chest+.21 + 6.47*t + (abs(v)**2-1)*2.23
            return body(alpha + (pi if back else 0),z,d)
        _panel(c,yoke,21,10,.63,'Strap')
        c.piping([yoke(-.97,i/20,.57) for i in range(-17,18)],.19,'Leather')
        _stitch(c,lambda x:yoke(-.826,1.56*x-.78,.78),42,'Canvas',.082,(3,16,23))
        if back:
            for h in (-1,1):
                c.piping([yoke(-.58,h*(.45+.29*t),.88) for t in (0,.25,.5,.75,1)],.31,'Orange',6)

    # Single chest sling runs around the right shoulder to the left hip.
    # The centre back stays thin enough to carry the detachable J7.
    def sling(t,v,d,back):
        f = .5+.5*t
        z = 4.3+f*(chest+2.2)
        y = -14.6+27*f+v*(3.12+.36*f)
        radius = _ease(shape,z)[1]
        angle = asin(max(-.986,min(.986,y/radius)))
        a = pi-angle if back else angle
        return body(a,z,1.15+d-.82*_crease(a,z,creases))
    for back in (True,False):
        s = -1 if back else 1
        _panel(c,lambda t,v,d:sling(t,s*v,d,back),5,39,.73,'Leather')
        for v in (-.74,.74):
            c.piping([sling(i/20,v,.74,back) for i in range(-19,20)],.118,'Canvas',5)
        # Worn stitching along the outer leather edge of the shoulder sling.
        for v in (-.79,.79):
            _stitch(c,lambda x:sling(1.84*x-.92,v,.916,back),54,'Canvas',.078,(9,34,35,42))
        # Sewn keeper loops double as mounting points for field kit.
        for t0 in ((-.46,-.29,-.12) if back else (-.46,-.29)):
            _panel(c, lambda t,v,d:sling(t0+t*.045,v*.91,d+.67,back),5,3,.59,'Strap')
            for v in (-.65,.65):
                c.piping([sling(t0+.021*k,v,1.33,back) for k in (-1,1)],.14,'Leather',5)
        for t in ((.39,.77) if back else (.49,)):
            center = sling(t,0,.98,back)
            up = (sling(t+.035,0,.98,back)-sling(t-.035,0,.98,back)).normalized()
            across = (sling(t,s*.37,.98,back)-sling(t,-s*.37,.98,back)).normalized()
            n = across.cross(up).normalized()
            across = up.cross(n)
            c.pad(center,n,up,(6.98,3.3,1.11),'Strap')
            for x in (-1,1):
                c.pad(center+across*(x*3.43)+n*.44,n,up,(.61,3.65,.74),'Steel')
            for x in (-1,1):
                c.pad(center+up*(x*1.58)+n*.55,n,up,(7.04,.52,.64),'Brass')
            c.pad(center+n*.63,n,up,(5.76,1.74,.32),'Leather')
            c.pad(center+n*.89,n,up,(1.18,2.62,.48),'Steel')
            c.stud(center+n*1.18,n,.39,'Brass')
        # Reinforce the diagonal junction under load with crossed thread.
        for sign in (-1,1):
            c.piping([sling(.136+.071*i,sign*.53*i,.85,back)
                      for i in (-1,-.5,0,.5,1)],.105,'Canvas',5)
        for v in (-.76,.76):
            c.stud(sling(.269,v,.83,back),(X*s),.33,'Brass')

    bridge = []
    for i in range(9):
        f = i/8
        row = []
        for v,d in ((-1,-.5),(1,-.5),(1,.19),(.71,.48),(-.71,.48),(-1,.19)):
            p = sling(1,v,d,False).lerp(sling(1,v,d,True),f)
            p.z += sin(pi*f)*(3.26-1.21*v+d)
            row.append(p)
        bridge.append(list(reversed(row)))
    c.loft(bridge,'Leather')

    # Three sample ampoules opposite the receiver.
    _radio(body,chest)
    for i in range(3):
        a = .4+i*.13
        n = V((cos(a),sin(a)*.78,0)).normalized()
        p = body(a,chest-18,.44)
        c.pad(p,n,Z,(2.21,4.23,1.72),'Leather')
        c.pad(p+n*.94,n,Z,(1.94,1.95,.52),'Strap')
        c.loft([_ring(p+n*.52+Z*z,X,Y,r,r,10) for z,r in
                ((1.95,.7),(2.45,.7),(2.64,.57),(3.36,.57),(3.47,.43))],
               ['Gunmetal','Brass','Signal' if i==1 else 'Steel','Gunmetal'])
    c.finish()
    _belt(hip,body)


def _belt(hip, body):
    c = _Cut('Greyline_Belt')
    def belt(a,z,r):
        return body(a,z+4+.58*sin(a-.4),r+1.28)
    c.loft([[belt(TAU*i/40,z,r) for i in range(40)]
            for z,r in ((-3,-1.41),(-2.82,.06),(-2.42,.4),(0,.23),
                        (2.23,.4),(2.64,.06),(2.83,-1.41))],
           ['Leather','Leather','Strap','Strap','Leather','Leather'],False)
    for a in (-2.81,-2.08,-1.37,-.42,.43,1.48,2.13,2.98):
        n = V((cos(a),sin(a)*.82,0)).normalized()
        p = belt(a,0,.23)
        c.pad(p,n,Z,(2.31,7.21,1.61),'Leather')
        c.stud(p+n*.81+Z*2.55,n,.39,'Brass')
    p = belt(0,0,.5)
    c.pad(p,X,Z,(9.97,5.7,1.72),'Leather')
    for s in (-1,1):
        c.pad(p+X*.97+Y*s*4.78,X,Z,(.78,5.57,.83),'Steel')
        c.pad(p+X*.97+Z*s*2.64,X,Z,(9.86,.78,.83),'Steel')
    c.pad(p+X*1.11+Y*1.67,X,Z,(6.51,.71,.75),'Brass')
    c.finish()

    gear = _Cut('Greyline_Kit','pelvis')
    for a,w,h,d,fabric in ((.88,8.39,10.13,3.67,'Leather'),
                            (-2.44,14.86,12.96,5.42,'Canvas'),
                            (-1.37,7.82,10.44,4.7,'Strap')):
        p = belt(a,0,-.24)-Z*(.5*h-2.66)
        n = V((cos(a),sin(a)*.74,0)).normalized()
        _pouch(gear,p,n,Z,w,h,d,fabric,w>10)
        if w>10:
            # A woven aid insignia on the fold-over flap, visible from behind.
            badge = p+n*(d*1.07+.71)+Z*4.34
            gear.pad(badge,n,Z,(3.22,3.22,.41),'Strap')
            gear.pad(badge+n*.23,n,Z,(2.54,.86,.24),'Ivory')
            gear.pad(badge+n*.28,n,Z,(.86,2.54,.23),'Ivory')
            for side in (-1,1):
                _stitch(gear,lambda t: p+n*5.51+Z*(t*6.4-5.26)+Z.cross(n)*side*5.77,
                        8,'Strap',.107)
    # Enamel flask against the right rear hip. A fabric loop keeps the cap.
    p = belt(2.4,0,.22)-Z*4.19
    n = V((-.74,.67,0)).normalized()
    u = Z.cross(n)
    gear.loft([_ring(p+Z*z,n,u,rx,ry,16,.82) for z,rx,ry in
               ((-8,1.77,3.74),(-7.3,2.88,5.22),(-5.71,3.44,5.73),
                (3.34,3.5,5.69),(5.61,2.88,4.79),(6.81,1.46,2.01))],
              ['Strap','Canvas','Canvas','Strap','Steel'])
    gear.loft([_ring(p+Z*z,n,u,r,r,14) for z,r in
               ((6.43,1.45),(7.26,1.45),(7.45,1.99),(9.12,2),(9.34,1.76))],
              ['Steel','Rubber','Rubber','Steel'])
    gear.piping([p+Z*8.35+u*1.86,p+Z*7.19+u*4.66,p+Z*3.88+u*5.26],.24,'Leather')
    for x in (-1,1):
        gear.pad(p+n*3.1+u*x*2.36-Z*.67,n,Z,(1.48,12.56,1.05),'Leather')
        gear.stud(p+n*3.73+u*x*2.36+Z*2.21,n,.34,'Brass')
    gear.finish()


def dress(bones):
    """Build a complete outfit in the empty scene used by the rig exporter."""
    _jacket(bones)
    for suffix, sign in (('_l',-1),('_r',1)):
        _sleeve(bones,suffix,sign)
        _leg(bones,suffix,sign)
        _boot(bones,suffix)
    scarf(bones)
