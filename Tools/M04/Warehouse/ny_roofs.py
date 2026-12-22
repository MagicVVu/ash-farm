"""Pitched neighbourhood roofs in district metres. The street is on the south side."""


def _attic(d, x, front, bottom, width, height, boarded):
    """Recessed-looking panes, a sill and either a sash or salvage boards."""
    def panel(mat, l, r, low, high, depth, slope=0):
        d.surface(mat, [(x+u, front-depth, bottom+t+u*slope)
                        for u,t in ((l,low),(r,low),(r,high),(l,high))], [(0,1,2,3)])

    a = width/2
    if hasattr(d,"residential_tile") and height>.24 and not boarded:
        from ny_glazing import window
        levels=[.1,height-.1]
        if .58*height+.027<height-.16:
            levels.insert(1,.58*height+.027)
        for low,high in zip(levels,levels[1:]):
            window(d.residential_tile(x,front),
                   [(x+u,front-.052,bottom+t) for u,t in
                    ((.1-a,low),(a-.1,low),(a-.1,high),(.1-a,high))],2,1,2)
    panel("wood", -a, a, 0, height, .014)
    panel("ink", .1-a, a-.1, .1, height-.1, .028)
    panel("zinc", -.035, .035, .1, height-.1, .038)
    if boarded:
        for t in (.31, .61):
            panel("wood", -a, a, height*t, height*t+.16, .066, .14)
    else:
        panel("zinc", .1-a, a-.1, .58*height, .58*height+.054, .049)
    d.block("steel", (x,front-.069,bottom), (width+.21,.19,.105))


def _pitched(d, r, x, y, a, b, z, rise, style, wall, sheet):
    front, back = y-b, y+b
    if style == "sawtooth":
        # Retrofitted workshops. The short faces are banks of clerestory glass.
        count = r.choice((2,3))
        step = 2*a/count
        for i in range(count):
            left = x-a+i*step
            peak = left+step*r.uniform(.74,.86)
            top = z+rise*r.uniform(.88,1.07)
            profile = [(left,z),(peak,top),(left+step,z)]
            _span(d, profile, front, back, wall, sheet, glazed=True)
            if hasattr(d,"residential_tile"):
                from ny_glazing import window
                window(d.residential_tile(left,front),
                       [(u+.036,v,t+.025) for u,v,t in
                        ((left+step,front,z),(left+step,back,z),(peak,back,top),(peak,front,top))],
                       6,1,3)
            # Match the glass slope. Thin face strips keep the many glazing
            # bars cheaper than solid beams; both ends seat in flashing.
            for j in range(1,6):
                v = front+2*b*j/6
                d.surface("zinc", [(u,v+off,t+.026) for u,t,off in
                                   ((peak,top,-.05),(left+step,z,-.05),
                                    (left+step,z,.05),(peak,top,.05))], [(0,1,2,3)])
        return

    dx = r.uniform(-.14,.14)*a
    profile = [(x-a,z),(x+dx,z+rise),(x+a,z)]
    if style == "gambrel":
        knee = r.uniform(.61,.73)
        height = z+rise*r.uniform(.68,.76)
        profile.insert(1, (x-a*knee,height))
        profile.insert(-1, (x+a*knee,height))
    _span(d, profile, front, back, wall, sheet)
    _attic(d, x+dx, front, z+.36, min(2.32,.39*a), min(1.49,.41*rise), r.random()<.38)


def _span(d, profile, front, back, wall, sheet, glazed=False):
    # Clockwise in XZ. Winding is reversed at the street end. Capped folds
    # and projecting rake boards share the exact pitch of the adjacent sheet.
    if hasattr(d,"residential_tile"):
        import ny_residential_detail
        tile = d.residential_tile(profile[0][0],front)
        ny_residential_detail.gable(tile,profile,front,back,glazed)
    for v,side in ((front,-1),(back,1)):
        outline = [(u,v,t) for u,t in profile]
        face = tuple(range(len(outline)))
        d.surface(wall, outline, [face[::-1] if side<0 else face])
        for (u,t),(p,q) in zip(profile,profile[1:]):
            d.surface("wood", [(u,v+side*.024,t-.14),(p,v+side*.024,q-.14),
                               (p,v+side*.024,q+.035),(u,v+side*.024,t+.035)],
                      [(0,1,2,3) if side<0 else (3,2,1,0)])
    for (u,t),(p,q) in zip(profile,profile[1:]):
        d.surface("ink" if glazed and q<t else sheet,
                  [(u,front,t),(p,front,q),(p,back,q),(u,back,t)], [(0,1,2,3)])
    for u,t in profile[1:-1]:
        d.block("rust" if glazed else "steel", (u,(front+back)/2,t), (.19,back-front+.13,.14))


def _hip(d, r, x, y, a, b, z, rise, sheet):
    # The two end hips meet a shortened ridge parallel to the street.
    k = a*r.uniform(.28,.52)
    ridge = y+b*r.uniform(-.12,.18)
    corners = [(x+u*a,y+v*b,z) for u,v in ((-1,-1),(1,-1),(1,1),(-1,1))]
    left, right = (x-k,ridge,z+rise), (x+k,ridge,z+rise)
    d.surface(sheet, corners+[left,right], [(0,1,5,4),(1,2,5),(2,3,4,5),(3,0,4)])
    for foot,head in zip(corners,(left,right,right,left)):
        d.beam("steel", foot, head, .13)
    d.beam("rust", left, right, .18)
    # A sloping dormer dies into the front roof plane, with no hidden box.
    u = x+r.uniform(-.48,.48)*k
    front = y-b
    high = .8*rise
    v, tail = front+.18*(ridge-front), front+.8*(ridge-front)
    low = z+.18*rise
    points = [(u+off,t,h) for off in (-1.28,1.28)
              for t,h in ((v,low),(v,z+high-.24),(tail,z+high))]
    d.surface("wood", points, [(0,3,4,1),(0,1,2),(3,5,4)])
    d.surface("steel", [points[i] for i in (1,4,5,2)], [(0,1,2,3)])
    _attic(d, u, v, low+.19, 1.84, .62*rise-.66, r.random()<.3)
    if hasattr(d,"residential_tile"):
        import ny_residential_detail
        ny_residential_detail.hip(d.residential_tile(x,y),corners,left,right,u,v,low,z+high-.24)


def build(d, r, x, y, w, h, z, style, wall):
    """Cover a rectangular top storey. Use a dedicated RNG for roof wear."""
    rise_factor = {"gable":.28, "hip":.235, "gambrel":.34, "sawtooth":.179}
    rise = max(2.55 if style=="hip" else 1.85, min(w,23)*rise_factor[style]*r.uniform(.88,1.12))
    sheet = r.choice(("shale","rust","concrete_dark","oxblood","dark"))
    a, b = w/2+r.uniform(.21,.38), h/2+r.uniform(.22,.36)
    d.block("steel", (x,y,z-.03), (2*a+.08,2*b+.08,.22))
    if style=="hip":
        _hip(d,r,x,y,a,b,z+.08,rise,sheet)
    else:
        _pitched(d,r,x,y,a,b,z+.08,rise,style,wall,sheet)

    # Stacks pierce the rear slope, well clear of the dormer and front windows.
    u = x+r.choice((-1,1))*a*r.uniform(.35,.61)
    v = y+b*r.uniform(.31,.69)
    height = rise+r.uniform(.58,1.48)
    d.block("rust", (u,v,z+height/2), (.86,.74,height))
    d.block("concrete_dark", (u,v,z+height), (1.05,.94,.18))
    d.surface("fissure", [(u+s*.31,v+t*.25,z+height+.096)
                          for s,t in ((-1,-1),(1,-1),(1,1),(-1,1))], [(0,1,2,3)])
    if hasattr(d,"residential_tile"):
        import ny_residential_detail
        ny_residential_detail.stack(d.residential_tile(x,y),u,v,z+height)
