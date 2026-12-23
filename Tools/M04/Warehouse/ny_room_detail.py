"""Eye-level, non-blocking fittings on the exact anchors used by ny_rooms.

Coordinates are metres from the finished floor. In each bay the viewer
approaches from -Y, regardless of which side of the aisle they walk along.
"""
from math import cos, sin, tau
from random import Random

from ny_rooms import _Bay, TV_DRAWERS


def _ribbon(p, mat, points, double=False):
    """A strip described as left/right pairs, also used on rolled edges."""
    faces = [(i,i+1,i+3,i+2) for i in range(0,len(points)-2,2)]
    if double:
        faces += [f[::-1] for f in faces]
    p.mesh(mat, points, faces)


def _rim(p, mat, x, y, z, outer, inner, projection, n=10):
    # A conical lip, useful for a recessed gauge or a convex speaker cone.
    points = [(x+r*cos(tau*i/n), y-d, z+r*sin(tau*i/n))
              for i in range(n+1) for r,d in ((inner,projection),(outer,0))]
    _ribbon(p,mat,points)


def _wire(p, mat, path, w=.018):
    # Parallel diagonal strips preserve the silhouette from off-axis views.
    _ribbon(p,mat,[(x+t,y+t*.42,z-t*.67) for x,y,z in path
                   for t in (-w*.5,w*.5)], True)


def _ledge(p, mat, x, y, z, width, depth, thick):
    # Omit the wall-facing side. Only upper shelves expose an underside.
    faces = [(0,1,5,4),(1,2,6,5),(3,0,4,7),(4,5,6,7)]
    if z>1.49 and thick<.1:
        faces.append((3,2,1,0))
    p.mesh(mat, [(x+i*width,y+j*depth,z-k*thick) for k in (1,0)
                 for i,j in ((-.5,-1),(.5,-1),(.5,0),(-.5,0))],
           faces)


def _vessel(p, x, y, floor, radius, height, mat, label="paper"):
    # Low-poly jar with a swaged shoulder and enamel cap.
    points = [(x+r*radius*cos(tau*i/6),y+r*radius*sin(tau*i/6),floor+h*height)
              for r,h in ((1,0),(1,.77),(.68,1)) for i in range(6)]
    faces = []
    for i in range(12):
        j = i-5 if i%6==5 else i+1
        faces.append((i,j,j+6,i+6))
    p.mesh(mat,points,faces)
    p.mesh(label,points[12:],[tuple(range(6))])
    p.panel(label,x,y-radius*.89,floor+height*.4, radius*.92,height*.34)


def _drape(p, mat, cx, y, z, width, length, fall, folds=6):
    # Strips turn down over the lip of the mattress or appliance. Alternating
    # depth, an uneven hem and a rolled edge read from across the street.
    grid = []
    for i in range(folds+1):
        x = cx+width*(i/folds-.5)
        a = .018+.038*(i%2)+.012*sin(2.56*i)
        grid += [(x,y+length,z+a*.41), (x,y+length*.86,z+a+.042),
                 (x,y-a,z+a), (x+.018*sin(i),y-a*1.42,z-fall+.04*cos(i*1.7))]
    p.mesh(mat,grid,[(n,n+1,n+5,n+4) for n in range(4*folds) if n%4!=3])
    for j in (0,4*folds):
        faces = [(i,i+1,i+5,i+4) for i in range(3)]
        edge = grid[j:j+4]
        x = edge[0][0]
        inset = [(x,y+length,z-.024), (x,y+length*.86,z-.024),
                 (x,y+.012,z-.024), (x,y+.012,edge[-1][2])]
        p.mesh(mat,edge+inset,faces if j else [f[::-1] for f in faces])


def _pillow(p, y, z):
    # The core pillow underneath the cover is rotated seven degrees.
    verts = []
    for j in (-1,0,1):
        for i in (-1,0,1):
            x,v = .46*i,.225*j
            verts.append((x*.993+v*.122-.03,y+v*.993-x*.122,
                          z+.664+.083*(1-i*i)+.048*(1-j*j)))
    p.mesh("paper",verts,[(i,i+1,i+4,i+3) for i in (0,1,3,4)])
    rim = (0,1,2,5,8,7,6,3,0)
    _ribbon(p,"canvas",[(verts[i][0],verts[i][1],h) for i in rim
                         for h in (verts[i][2],z+.536)])


def _fixtures(p, mat):
    # Downturned reflector and a lit strip below the existing black hood.
    _ribbon(p,"zinc",[(x,y,z) for y,z in ((-.69,2.745),(-.81,2.693),(-.84,2.72))
                       for x in (-1.66,1.66)],True)
    p.panel(mat, .14,-.845,2.714, 2.47,.031)
    for x in (-1.46,1.46):
        p.panel("rust",x,-.713,2.828,.103,.177)
        p.panel("old_paint",x,-.72,2.828,.067,.054)


def _wall_fittings(room, p, q, style, w, h, rng):
    """Room identification, service runs and the patched rear clerestory."""
    from ny_architecture import printed

    def placard(bay, x, y, z, width, height, rect, tilt=0):
        printed(bay.d,[bay.at(x+i*width+j*tilt,y,z+j*height) for i,j in
                       ((-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5))],rect)

    # The fascia's small type on the lintel doubles as the department name.
    # Leave the medical cross, bookcase, aerials and extractor unobstructed.
    if style in (0,1,6,7):
        p.panel("rust",0,-.048,2.475,2.68,.399)
        placard(p,0,-.057,2.475,2.6,.356,(style%2*1024,style//2*144,1024,144))
    if style in (1,3,5,6,7,8,9):
        side = rng.choice((-1,1))
        if style==6:
            side = 1
        placard(q,side*1.079,-.049,1.79,.568,.839,(320*(style%4),1424,320,480),.042)
        q.panel("canvas",side*1.079,-.058,2.21,.151,.041)
    back=h*.5-.24
    span=w-.52
    tint=("patina","oxblood","painted","steel","olive","wood","patina",
          "brass","olive","painted")[style]
    # Guard rail and a line of individually divided panes. The bunk and
    # scorched impact on the rear wall are kept clear of the notice board.
    room.panel(tint,0,back-.009,1.506,span,.145)
    room.panel("zinc",0,back-.017,1.593,span,.027)
    room.panel("steel",0,back-.014,.097,span,.142)
    for side in (-1,1):
        count=max(2,round(span/3.58))
        for i in range(1,count):
            room.panel("steel",side*span*.5*i/count,back-.019,2.064,.063,.916)
    room.panel("wood",0,back-.034,1.027,1.943,1.138)
    room.panel("olive",0,back-.042,1.027,1.846,1.034)
    for i in range(3):
        placard(room,(i-1)*.579,back-.054-.006*i,1.034+rng.uniform(-.039,.039),
                .52,.783,(320*((style+i)%4),1424,320,480),rng.uniform(-.073,.073))
    # Power bus along the ceiling, bent brackets and a slack wire just
    # below it. The minimum height above the walking surface is 2.37 m.
    run=h*.297
    for side in (-1,1):
        u=side*min(w*.327,5.68)
        room.box("steel",u,0,2.983,.111,h-.52,.08)
        room.panel("rust",u,run-.219,2.9,.229,.23)
        room.panel("brass",u,run-.229,2.914,.099,.05)
        _wire(room,"rubber",[(u*t,run-.253,2.92-.53*sin(t*tau/2))
                             for t in (0,.2,.4,.6,.8,1)],.046)


def _laundry(p, q, rng):
    for i in range(3):
        x = 1.09*(i-1)
        _rim(p,"steel",x,-1.016,.66,.423,.345,.076)
        p.mesh("zinc",[(x+u,-1.034,.66+v) for u,v in
                       ((-.316,.02),(-.291,-.029),(.019,.319),(-.047,.32))],[(0,1,2,3)])
        p.panel("old_paint",x+.29,-1.025,1.278,.064,.061)
        p.panel("zinc",x+.16,-1.025,1.278,.077,.062)
        _ledge(p,"rust",x-.365,-.995,.759,.12,.12,.19)
        for k in range(3):
            p.panel("ink",x+.21,-.999,.177+k*.029,.48,.013)
    for x in (-1.05,1.05):
        p.beam("brass",(x,-.177,1.617),(x,-.177,2.09),.046)
    p.beam("steel",(-1.18,-.177,2.09),(1.18,-.177,2.09),.05)
    _vessel(p,.82,-.61,1.615,.13,.41,"painted")
    _vessel(p,1.17,-.54,1.615,.11,.36,"enamel","old_paint")
    _drape(p,"olive",-.52,-.981,1.618,.72,.67,.37,5)


def _shop(p, q, rng, clinic):
    for i in range(4):
        z = .18+.49*i
        _ledge(p,"zinc" if clinic else "wood",0,-.51,z,3.19,.31,.049)
        for k in range(5):
            if (i+3*k)%7==1 or (i+2*k)%3==1:
                continue
            height = .19+.06*((2*i+k)%4)
            x = .585*(k-2)
            y = -.56-rng.uniform(.112,.219)
            mat = rng.choice(("enamel","ceramic","patina") if clinic else
                             ("olive","canvas","rust","ochre","oxblood"))
            _ledge(p,mat,x,-.528,z+height,.499,-.528-y,height)
            p.panel("oxblood" if clinic else "paper",x,y-.009,z+.091,.34,.085)
            if clinic:
                p.panel("paper",x,y-.017,z+.09,.117,.024)
                p.panel("paper",x,y-.023,z+.09,.034,.081)
            else:
                p.panel("soot",x-.033,y-.017,z+.095,.192,.021)
    if clinic:
        _drape(q,"paper",-.36,-2.204,.812,1.26,.84,.33,5)
        for x in (-1.276,-1.066):
            _vessel(p,x,-.698,.67,.082,.233,"oxblood")
    else:
        for x in (-.86,.28):
            for i in range(6):
                u = x+(i%3-1)*.28
                v = -2.48+.327*(i//3)
                mat = rng.choice(("ochre","canvas","carrot","rust"))
                size = rng.uniform(.103,.136)
                p.mesh(mat,[(u+a*size,v+b*size,.795+c*size) for a,b,c in
                           ((-1,0,.49),(.13,-1,.44),(.96,.04,.46),(.08,.97,.45),
                            (.26,-.13,1.12),(-.24,.11,-.26))],
                       [(i,(i+1)%4,4) for i in range(4)]+[((i+1)%4,i,5) for i in range(4)])
            p.panel("paper",x,-2.784,.647,.35,.161)
            p.panel("ink",x,-2.792,.656,.23,.037)


def _radio(p, q, rng):
    for x in (-.77,.77):
        # Copper CRT reveal, phosphor grid, switches and projecting selectors.
        a = x-.12
        for edge in (-1,1):
            p.panel("rust",a+edge*.487,-.805,1.41,.036,.88)
            p.panel("zinc",a,-.809,1.41+edge*.421,1.02,.036)
        for k in range(5):
            p.panel("patina" if x<0 else "steel",a+.194*(k-2),-.784,1.41,.008,.784)
        for k in range(3):
            p.panel("painted",a,-.786,1.21+.2*k,.91,.009)
            _rim(p,"steel",x+.52,-.776,1.16+.25*k,.08,.061,.052,6)
            p.dial("brass" if k==1 else "ceramic",x+.52,-.831,1.16+.25*k,.062)
            p.panel("old_paint" if k else "warm",a-.37+.12*k,-.779,.944,.082,.039)
        _ledge(p,"steel",x,-.944,.774,1.41,.091,.59)
        for k in range(6):
            p.panel("ink",x-.53+.106*k,-1.046,.488,.05,.334)
        p.panel("paper",x+.351,-1.047,.59,.298,.078)
        p.panel("old_paint",x+.352,-1.047,.401,.376,.047)
    _wire(p,"old_paint",[(-.26,-.827,1.148),(-.21,-1.06,.93),(-.02,-1.122,.667),
                         (.246,-1.12,.636),(.44,-.94,.89),(.43,-.777,.964)],.029)
    _wire(p,"rubber",[(1.36,-.39,1.94),(1.48,-.28,2.42),(.83,-.28,2.25),
                      (.15,-.34,2.32),(-.43,-.49,2.759)],.038)


def _kitchen(p, q, rng):
    # Battered stove, shield behind the hob and a discoloured saucepan lid.
    p.panel("ceramic",0,-.018,1.46,3.24,.98)
    for k in range(8):
        p.panel("grease",.348*(k-3.5),-.027,1.45,.014,.951)
    for k in range(3):
        p.panel("concrete_dark",0,-.035,1.22+.245*k,3.19,.012)
    p.panel("old_paint",0,-1.067,2.184,3.08,.042)
    p.box("warm",0,-.616,2.043,2.38,.091,.042)
    p.box("steel",-.54,-1.062,.679,1.62,.111,.065)
    for k in range(4):
        p.panel("rust" if k==1 else "steel",-.54,-1.019,.26+.102*k,1.44,.029)
    for k in range(5):
        p.panel("paper",-1.23+.38*k,-1.032,.849,.022,.049)
    p.drum("rust",-.55,-.57,1.44,1.475,.357)
    p.box("dark",-.55,-.57,1.51,.213,.073,.076)
    _ledge(p,"wood",.86,-.222,.981,1.03,.67,.031)
    for k in range(3):
        _vessel(p,.57+.279*k,-.41-.16*(k%2),.982,.102,.24+.05*k,
                ("olive","oxblood","enamel")[k],"old_paint")
    _drape(p,"olive",-.92,-1.126,.713,.58,.097,.485,4)
    for x in (-1.04,1.04):
        _vessel(q,x,-1.94,.871,.078,.131,"ceramic","soot")


def _library(p, q, rng):
    for i in range(5):
        z = .14+.46*i
        _ledge(p,"wood",0,-.383,z,3.19,.251,.039)
        for k in range(15):
            if (i+5*k)%11 in (5,6):
                continue
            x = .193*(k-7)
            h = .23+.026*((3*k+i)%7)
            if (i+k)%4:
                if k%3:
                    p.panel("brass" if i%2 else "paper",x,-.426,z+h-.052,.123,.021)
                continue
            d = rng.uniform(.096,.19)
            _ledge(p,rng.choice(("oxblood","olive","painted","rust")),x,-.393,z+h,.155,d,h)
            p.panel("brass",x,-.401-d,z+h-.05,.121,.017)
            p.panel("paper",x,-.401-d,z+.064,.083,.049)
    # Pages lifted from the binding, one corner bent.
    q.mesh("paper",[(-1.2,-1.93,.884),(-.94,-1.91,.943),(-.65,-1.89,.891),
                    (-1.12,-1.55,.883),(-.872,-1.55,.941),(-.592,-1.54,.888)],
           [(0,1,4,3),(1,2,5,4)])


def _dorm(p, q, rng):
    for z,mat in ((0,"olive"),(1.34,"oxblood")):
        _drape(q,mat,0,-2.588,z+.563,1.25,1.379,.257,7)
        _pillow(q,-.75,z)
    # A ladder and a partially drawn privacy curtain hang on the bunks.
    for x in (.206,.575):
        q.box("steel",x,-2.66,1.01,.042,.051,2.02)
        q.box("wood",x,-2.568,1.041,.045,.22,.051)
    for j in range(5):
        q.box("rust",.39,-2.66,.26+j*.336,.37,.054,.037)
    q.beam("steel",(-.591,-.46,2.19),(-.591,-2.48,2.19),.049)
    _ribbon(q,"canvas",[(x,-.58-i*.079,z) for i in range(8)
                         for x,z in ((-.642-.059*(i%2),1.374+.048*(i%3)),(-.59,2.19))],True)
    for i in range(5):
        x = .63*(i-2)
        p.panel("paper",x,-.698,1.62,.298,.109)
        p.panel("soot",x,-.705,1.632,.184,.026)
    _ledge(q,"wood",-1.01,0,.892,.667,.654,.102)
    _vessel(q,-1.031,-.371,.897,.087,.16,"painted")


def _lounge(p, q, rng):
    for x in (-1.36,1.36):
        _rim(p,"steel",x,-.606,.92,.198,.156,.051)
        _rim(p,"zinc",x,-.658,.92,.154,.055,-.024)
        p.dial("dark",x,-.641,.92,.057)
    # Residual test bars and a star crack in the dead half of the display.
    for k,mat in enumerate(("paper","old_paint","patina","olive","oxblood","painted")):
        p.panel(mat,-.762+.188*k,-.607,1.54,.172,.26-.031*(k%3))
    for x,z in ((.97,.91),(.68,1.72),(.97,1.62),(.03,.761),(.35,1.34)):
        _wire(p,"zinc",[(.532,-.616,1.216),(.36*x+.384,-.618,.42*z+.71),(x,-.621,z)],.014)
    for k,x in enumerate(TV_DRAWERS):
        _ledge(p,"rust" if k==1 else "wood",x,-.676,.519,.997,.105,.386)
        p.panel("brass",x,-.789,.388,.354,.057)
    _drape(q,"olive",-.58,-1.444,.624,.916,.891,.418,6)
    _vessel(q,.327,-2.36,.443,.082,.138,"ceramic","soot")
    q.mat("paper",-.227,-2.412,.452,.371,.263)


def _nursery(p, q, rng):
    for z in (.51,1.49):
        for i in range(7):
            x,y = .41*(i-3),-.51-.24*(i%2)
            for side in (-1,1):
                # Curled leaf folded around a central vein behind the old blades.
                h = rng.uniform(.414,.668)
                points = [(x,y,z+.16),(x-.083,y+.168*side,z+h*.825),
                          (x+.017,y+.148*side,z+h*.908),(x+.117,y+.154*side,z+h*.76),
                          (x+.064,y+.31*side,z+h)]
                faces = [(0,1,2),(0,2,3),(1,4,2),(2,4,3)]
                p.mesh("leaf" if i%3 else "olive",points,
                       faces+[f[::-1] for f in faces] if side<0 else [f[::-1] for f in faces])
            p.panel("paper",x,-1.149,z,.19,.092)
            p.panel("soot",x,-1.158,z+.012,.11,.02)
        p.box("steel",0,-1.151,z-.084,3.035,.039,.051)
    _wire(p,"brass",[(1.51,-1.1,2.47),(1.62,-1.13,2.26),(1.63,-1.15,1.2),
                     (1.52,-1.16,.811),(1.49,-1.17,.496)],.047)
    _ledge(p,"painted",-1.49,-1.066,1.381,.198,.141,.363)
    p.panel("warm",-1.49,-1.217,1.26,.132,.041)
    p.panel("old_paint",-1.49,-1.217,1.163,.132,.041)


def _purifier(p, q, rng):
    for x in (-.79,.79):
        for z in (.259,1.895,2.138):
            _ribbon(p,"rust" if z<2 else "zinc",
                    [(x+.654*cos(tau*k/10),-.76+.654*sin(tau*k/10),z+dz)
                     for k in range(5,11) for dz in (.041,-.04)])
        _rim(p,"brass",x,-1.417,1.48,.224,.188,.056)
        for k in range(7):
            a = tau*(k/9-.083)
            p.panel("ink",x+.145*cos(a),-1.438,1.48+.145*sin(a),.015,.026)
        _rim(p,"oxblood",x,-1.667,.79,.146,.115,.01)
        for angle in (0,tau/3,2*tau/3):
            _wire(p,"steel",[(x,-1.655,.79),(x+.134*cos(angle),-1.669,.79+.134*sin(angle))],.027)
    p.box("steel",0,-1.093,.416,.101,.103,.832)
    p.box("patina",0,-1.093,.824,.632,.11,.118)
    p.panel("frost",0,-1.154,.826,.213,.047)
    for x in (-.79,.79):
        p.panel("paper",x,-1.378,1.079,.311,.112)
        p.panel("painted",x,-1.386,1.082,.236,.041)


_PLANS = (_laundry, _shop, _shop, _radio, _kitchen, _library, _dorm, _lounge,
          _nursery, _purifier)


def decorate(detail, style, x, y, w, h, first, second, home):
    """Share placement only. This pass never advances the parcel random stream."""
    rng = Random(1000003*round(509*x)+round(109*y))
    p,q,home = (_Bay(detail,b.x,b.y,b.side) for b in (first,second,home))
    _fixtures(p,"frost" if style in (0,2,8,9) else "warm")
    _fixtures(q,"warm")
    # The bedding, cabinet pull and quilt over the foot of the survivor cot
    # remain legible through the second opening even in the deepest rooms.
    _drape(home,rng.choice(("olive","canvas","paper")),
           0,-2.295,.563,1.248,1.341,.31,5)
    _pillow(home,-.47,0)
    home.panel("rust",1.16,-.8,.427,.624,.345)
    home.panel("brass",1.16,-.811,.479,.231,.039)
    room = _Bay(detail,x,y)
    _wall_fittings(room,p,q,style,w,h,Random(round(x*31+y*107)))
    run = h*.297
    room.box("rust",0,run,2.981,w-.48,.188,.118)
    room.box("steel",0,run-.143,2.928,w-.48,.103,.119)
    room.box("dark",0,run-.126,2.82,1.789,.269,.123)
    room.panel("warm",0,run-.269,2.809,1.542,.058)
    plan = _PLANS[style]
    if plan is _shop:
        plan(p,q,rng,clinic=style==2)
    else:
        plan(p,q,rng)
