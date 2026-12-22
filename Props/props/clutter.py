"""Containers and clutter: barrels, crates, chest, sacks, vessels, rubble, bones, books, tableware."""
import math
from mathutils import Matrix, Vector, Euler, noise
from kit import prop

def place(b, start, loc=(0,0,0), rot=(0,0,0), scale=1):
    """Moves everything added since vertex `start` as one group: scale, then rotate (degrees), then translate."""
    M = Matrix.Translation(loc) @ Euler([math.radians(a) for a in rot]).to_matrix().to_4x4() @ Matrix.Scale(scale, 4)
    for i in range(start, len(b.verts)): b.verts[i] = M @ b.verts[i]

# ---- barrels
def barrel(b, r=.2, h=.55, loc=(0,0,0), rot=(0,0,0), lying=False):
    """r includes the hoops; loc is the center of the bottom. Upright: grooved staves, hidden undersides dropped (490 tris).
    Lying: flat staves, both ends finished (476)."""
    s, n, t = len(b.verts), 12, .012
    R = r - t
    prof = [(R*.82, 0), (R, h*.3), (R, h*.7), (R*.82, h)]
    def rad(z):
        for (r0, z0), (r1, z1) in zip(prof, prof[1:]):
            if z <= z1: return r0 + (r1-r0)*(z-z0)/(z1-z0)
        return prof[-1][0]
    dirs = [Vector((math.cos(2*math.pi*i/n), math.sin(2*math.pi*i/n), 0)) for i in range(n)]
    rin, deep = R*.82 - .032, .035
    for i in range(n):
        p, q = dirs[i], dirs[(i+1) % n]; V, F = [], []
        for pr, z in prof:
            up = Vector((0, 0, z))
            ring = [p*pr, q*pr] if lying else [p*(pr-.012), p.lerp(q, .1)*pr, p.lerp(q, .9)*pr, q*(pr-.012)]
            V += [v + up for v in ring]
        w = len(V)//len(prof)
        for k in range(len(prof)-1):
            for j in range(w-1): a = k*w+j; F.append((a, a+1, a+1+w, a+w))
        for z, zi, top in ((h, h-deep, True), (0, deep, False)):
            if not top and not lying: continue
            c = len(V); V += [p*rin + Vector((0,0,z)), q*rin + Vector((0,0,z)), p*rin + Vector((0,0,zi)), q*rin + Vector((0,0,zi))]
            edge = list(range((len(prof)-1)*w, len(prof)*w)) if top else list(range(w))
            rim, wall = edge + [c+1, c], (c+3, c+2, c, c+1)
            F += [rim, wall] if top else [rim[::-1], wall[::-1]]
        b.mesh(V, F, mat="wood")
    for z, top in ((h-deep, True), (deep, False)):
        if not top and not lying: continue
        for strip in ((4,5,6,7,8), (3,4,8,9), (2,3,9,10), (10,11,0,1,2)):
            b.mesh([dirs[i]*rin + Vector((0,0,z)) for i in strip], [tuple(range(len(strip)))[::1 if top else -1]], mat="wood_light" if top else "wood", rnd=b.rng.uniform(0, .7))
    for f, w in ((.055, .055), (.29, .045), (.71, .045), (.945, .055)):
        z0, z1 = h*f - w/2, h*f + w/2
        pr = [(rad(z0)+t, z0), (rad(z1)+t, z1), (rad(z1)-.014, z1)]
        if lying: pr.insert(0, (rad(z0)-.004, z0))
        b.lathe(pr, mat="iron", n=n, rnd=b.rng.uniform(.1, .5))
    place(b, s, loc, rot)

def chock(b, x, y, r, length, side, yaw=0):
    """Wedge under a barrel lying along Y whose axis is at x; side = +1 / -1."""
    k = r/.2
    pts = [(side*px*k, pz*k) for px, pz in ((.075, 0), (.235, 0), (.225, .1), (.17, .105))]
    s = len(b.verts); b.prism(pts, length, mat="wood_dark"); place(b, s, (x, y, 0), (0, 0, yaw))

@prop("Barrel_A")
def barrel_a(b): barrel(b)

@prop("Barrel_B")
def barrel_b(b):
    s = len(b.verts)
    barrel(b, loc=(0, .275, .2), rot=(90, 0, 0), lying=True)
    for side in (-1, 1): chock(b, 0, .02*side, .2, .2, side)
    place(b, s, rot=(0, 0, 90))

@prop("Barrel_Stack")
def barrel_stack(b):
    r, h, x = .22, .6, .232
    for cx, cz, dy, roll in ((-x, r, -.02, 0), (x, r, .025, 30), (0, r+math.sqrt(4*r*r-x*x)-.006, -.01, 60)):
        s = len(b.verts); barrel(b, r, h, loc=(0, 0, -h/2), lying=True)
        place(b, s, rot=(0, 0, roll)); place(b, s, (cx, dy, cz), (90, 0, 0))
    for side in (-1, 1):
        for y in (-.1, .12): chock(b, side*x, y, r, .09, side)

# ---- crates
def crate(b, S=.45, H=None, loc=(0,0,0), yaw=0, detail=2, open_top=False, mat="wood", brace=1):
    """Framed plank crate, S square and H tall. detail 2: iron corners and separate planks (~370 tris); 1: no iron (~310)."""
    H = H or S; s = len(b.verts); w = S*.13; c = S/2 - w/2; t = .02; n = 4 if S > .3 else 3
    face, core = S/2 - .018, S/2 - .032
    if open_top:
        q = core - .008
        V = [(x, y, z) for z in (.03, H-.012) for x, y in ((-q,-q), (q,-q), (q,q), (-q,q))]
        b.mesh(V, [(i+4, (i+1)%4+4, (i+1)%4, i) for i in range(4)] + [(0,1,2,3)], mat="wood_dark", rnd=.1)
        V = [(x, y, z) for z in (.03, H-.03) for x, y in ((-core,-core), (core,-core), (core,core), (-core,core))]
        b.mesh(V, [(i, (i+1)%4, (i+1)%4+4, i+4) for i in range(4)], mat="wood_dark", rnd=.1)
    else: b.box((2*core, 2*core, H-.05), (0, 0, H/2), mat="wood_dark", rnd=.1, skip="-z")
    span = S - 2*w + .01; pw = span/n
    for side in range(4):
        s1 = len(b.verts)
        for i in range(n):
            b.box((pw-.007, t, H-w), ((i-(n-1)/2)*pw, -face+t/2+b.rng.uniform(0, .004), H/2), mat=mat, skip="+y -z +z")
        rail = S - 2*w + .006
        b.box((rail, w*.8, w), (0, -S/2+w*.4+.005, w/2), mat=mat, rnd=b.rng.uniform(.5, 1), skip="-x +x -z")
        b.box((rail, w*.8, w), (0, -S/2+w*.4+.005, H-w/2-.004), mat=mat, rnd=b.rng.uniform(.5, 1), skip="-x +x")
        if brace:
            iw, ih = S-2*w, H-2*w; a = math.degrees(math.atan2(ih, iw))
            L = math.hypot(iw, ih) - w*.35
            b.box((L, .016, w*.72), (0, -face-.003, H/2), rot=(0, a if (side % 2) == (brace-1) else -a, 0), mat=mat, rnd=b.rng.uniform(.5, 1), skip="+y")
        b.box((w, w, H), (-c, -c, H/2), mat=mat, rnd=b.rng.uniform(.5, 1), skip="-z")
        if detail > 1:
            b.box((w+.014, w+.014, w*.9), (-c-.001, -c-.001, H-w*.45+.005), mat="iron", rnd=.35)
        place(b, s1, rot=(0, 0, 90*side))
    if not open_top:
        for i in range(n):
            b.box((span+.02, pw-.007, t), (0, (i-(n-1)/2)*pw, H-.028+b.rng.uniform(0, .005)), mat=mat, skip="-x +x -z")
    place(b, s, loc, (0, 0, yaw))

@prop("Crate_A")
def crate_a(b): crate(b, .445)

@prop("Crate_B")
def crate_b(b):
    S, H = .345, .315
    crate(b, S, H, open_top=True, detail=1)
    b.rock((.262, .262, .09), (0, 0, H-.045), mat="hay", sub=2, rough=.06, rnd=.3)
    b.rock((.15, .1, .09), (-.03, -.075, H-.012), mat="hay", sub=1, rough=.1, rnd=.9)
    s = len(b.verts); n = 4; L = .345
    for i in range(n):
        b.box((L/n-.006, L-.004*(i % 3), .022), ((i-1.5)*L/n, 0, 0), mat="wood_light", rnd=.15+.25*i)
    for y in (-.11, .11): b.box((L-.03, .045, .02), (0, y, .019), mat="wood", rnd=.8, skip="-z")
    place(b, s, (0, .012, H+.042), (-10, 2, 5))

@prop("Crate_Stack")
def crate_stack(b):
    crate(b, .5, .5, (-.2, .2, 0), 3)
    crate(b, .42, .4, (.265, .16, 0), -6, brace=2, mat="wood_light")
    crate(b, .34, .34, (-.16, -.275, 0), 14, brace=2)
    crate(b, .38, .38, (-.14, .2, .495), -17, brace=2, detail=1)

# ---- chest
@prop("Chest")
def chest(b):
    W, D, H, L = .455, .315, .2, .145         # wood box; the iron adds the rest
    # box: two courses of planks, dark lined inside
    for z0, z1, o in ((.012, .105, 0), (.107, H, .002)):
        for y in (-1, 1): b.box((W-o, .028, z1-z0), (0, y*(D/2-.014), (z0+z1)/2), mat="wood")
        for x in (-1, 1): b.box((.028, D-.05, z1-z0), (x*(W/2-.0145), 0, (z0+z1)/2), mat="wood", skip="-y +y")
    ix, iy = W/2-.031, D/2-.031
    V = [(x, y, z) for z in (.03, H-.003) for x, y in ((-ix,-iy), (ix,-iy), (ix,iy), (-ix,iy))]
    b.mesh(V, [(i+4, (i+1)%4+4, (i+1)%4, i) for i in range(4)] + [(0,1,2,3)], mat="wood_dark", rnd=0)
    for y in (-1, 1): b.box((W+.02, .02, .04), (0, y*(D/2+.002), .02), mat="wood_dark", rnd=.8, skip="-z")
    for x in (-1, 1): b.box((.02, D-.016, .04), (x*(W/2), 0, .02), mat="wood_dark", rnd=.8, skip="-z -y +y")
    bx = W/2 - .024
    for x in (-1, 1):
        for y in (-1, 1): b.box((.058, .04, H-.036), (x*(bx+.002), y*(D/2-.011), .036+(H-.036)/2-.001), mat="iron", rnd=.4, skip="-z")
        b.tube([(x*(W/2-.004), -.05, .14), (x*(W/2+.018), -.042, .105), (x*(W/2+.018), .042, .105), (x*(W/2-.004), .05, .14)], .0125, n=4, mat="iron", rnd=.8, caps=False)
    b.box((.09, .02, .085), (0, -D/2-.004, .15), mat="gold", rnd=.5, skip="+y")
    b.box((.022, .01, .04), (0, -D/2-.0155, .14), mat="coal", rnd=0, skip="+y")
    for x in (-.1, .1): b.box((.045, .014, .07), (x, D/2+.005, H-.036), mat="iron", rnd=.7, skip="-y")
    # lid: planked half barrel, hollow
    n = 6; hz = H + .003
    def arc(ry, rz): return [(-ry*math.cos(math.pi*i/n), hz + rz*math.sin(math.pi*i/n)**.8) for i in range(n+1)]
    out, inn, x0, xi = arc(D/2+.002, L-.012), arc(D/2-.03, L-.042), W/2+.001, W/2-.03
    for (y0, z0), (y1, z1) in zip(out, out[1:]):
        b.mesh([(-x0,y0,z0), (x0,y0,z0), (x0,y1,z1), (-x0,y1,z1)], [(0,1,2,3)], mat="wood", part="Lid")
    for (y0, z0), (y1, z1) in zip(inn, inn[1:]):
        b.mesh([(-xi,y0,z0), (xi,y0,z0), (xi,y1,z1), (-xi,y1,z1)], [(3,2,1,0)], mat="wood_dark", rnd=.1, part="Lid")
    for x in (-1, 1):
        b.mesh([(x*x0, y, z) for y, z in out], [tuple(range(n+1))[::-x]], mat="wood", rnd=.3, part="Lid")
        b.mesh([(x*xi, y, z) for y, z in inn], [tuple(range(n+1))[::x]], mat="wood_dark", rnd=.05, part="Lid")
    o, i_ = D/2+.002, D/2-.03
    b.mesh([(-x0,-o,hz), (x0,-o,hz), (x0,o,hz), (-x0,o,hz), (-xi,-i_,hz), (xi,-i_,hz), (xi,i_,hz), (-xi,i_,hz)],
           [(j, j+4, (j+1)%4+4, (j+1)%4) for j in range(4)], mat="wood_dark", rnd=.6, part="Lid")
    big = arc(D/2+.012, L)
    for x in (-bx-.002, bx+.002):
        V = [(x+dx, y, z) for dx in (-.03, .03) for y, z in big]; V += [(x+dx, y, z) for dx in (-.03, .03) for y, z in out]
        m = n+1; F = []
        for j in range(n): F += [(j, j+m, j+1+m, j+1), (j+2*m, j+1+2*m, j+1+3*m, j+3*m), (j+2*m, j, j+1, j+1+2*m), (j+m, j+3*m, j+1+3*m, j+1+m)]
        F += [(0, 2*m, 3*m, m), (n, n+m, n+3*m, n+2*m)]
        b.mesh(V, F, mat="iron", rnd=.55, part="Lid")
    b.box((.055, .022, .075), (0, -D/2-.012, H+.012), mat="gold", rnd=.9, part="Lid")
    b.pivot("Lid", (0, D/2, H))

# ---- sacks
def sack(b, loc=(0,0,0), rot=(0,0,0), scale=1, detail=2, slump=0, rnd=None):
    """Tied grain sack .3 wide and .3 tall. slump > 0: lying down, flattened where it meets its support (pre-placement)."""
    s = len(b.verts); n = 12 if detail > 1 else 10; ph = b.rng.uniform(0, 6)
    prof = [(0, 0), (.105, 0), (.142, .035), (.148, .1), (.118, .172), (.042, .218), (.04, .234), (.075, .285), (.058, .3), (0, .255)]
    if detail < 2: prof = [(0, 0), (.115, .004), (.148, .055), (.138, .14), (.042, .218), (.04, .234), (.074, .296), (0, .26)]
    ids = b.lathe(prof, mat="burlap", n=n, rnd=rnd)
    off = Vector([b.rng.uniform(-9, 9) for _ in range(3)])
    def shape(v):
        a = math.atan2(v.y, v.x); fold = max(0, min(1, (v.z-.09)/.1)); k = 1
        if .02 < v.z: k += .085*noise.noise(v*9 + off)
        k += .13*fold*math.cos(a*n/2 + .01) if not .2 < v.z < .24 else 0
        return (v.x*k, v.y*k, v.z + (.012*math.sin(a*2+ph) if v.z > .28 else 0))
    b.warp(ids, shape)
    b.torus(.044, .014, (0, 0, .226), mat="leather", n=8 if detail > 1 else 6, m=4 if detail > 1 else 3, rnd=.8)
    if detail > 1:
        b.rock((.04, .035, .035), (.0, -.058, .226), mat="leather", rnd=.9)
        for x in (-1, 1): b.tube([(0, -.056, .226), (x*.032, -.1, .2), (x*.045, -.143, .145)], [.011, .011, .009], n=4, mat="leather", rnd=.6)
    if slump:
        place(b, s, (0, 0, .125), (90, 0, 0))        # neck points at -Y
        b.warp(range(s, len(b.verts)), lambda v: (v.x*1.08, v.y, max(v.z, .0)*.92 if v.z < .06 else v.z*.92))
        b.warp(range(s, len(b.verts)), lambda v: (v.x, v.y, v.z - .055*max(0, min(1, (-v.y-.14)/.1))))
        b.warp(range(s, len(b.verts)), lambda v: (v.x, v.y, max(v.z, 0)))
    place(b, s, loc, rot, scale)

@prop("Sack", sharp=60)
def sack_(b): sack(b)

@prop("Sack_Pile", sharp=60)
def sack_pile(b):
    k = 1.36
    for x, y, yaw, r in ((-.2, .02, -8, .2), (.21, .0, 12, .7), (-.18, .06, 172, .5), (.2, .05, 190, .95)):
        sack(b, (x, y, 0), (0, 0, yaw), k, 1, 1, r)
    sack(b, (.02, .16, .245), (4, 0, -28), k, 1, 1, .4)
    sack(b, (-.33, -.32, 0), (0, 0, 20), 1.05, 2, 0, .85)

# ---- vessels
@prop("Pot_Clay")
def pot(b):
    n = 14
    ids = b.lathe([(.068, 0), (.112, .075), (.1235, .15), (.105, .215), (.072, .245), (.094, .285), (.09, .3), (.07, .292), (.056, .245), (.095, .19), (.085, .06), (0, .04)], mat="clay", n=n, rnd=.6)
    for i, dz in ((3, .008), (4, .032), (5, .012)):  # chipped lip, front right
        for ring in (5, 6, 7):
            v = b.verts[ids[ring*n + (i+7) % n]]; v.z -= dz if ring else 0
    b.lathe([(.1195, .128), (.128, .135), (.1275, .158), (.116, .168)], mat="ceramic", n=n, rnd=.4)
    b.lathe([(.075, .236), (.083, .243), (.075, .252)], mat="rope", n=n, rnd=.5)

@prop("Bucket")
def bucket(b):
    n, h = 10, .2; r0, r1, t = .078, .1, .016
    d = [Vector((math.cos(2*math.pi*i/n), math.sin(2*math.pi*i/n), 0)) for i in range(n)]
    tops = [h + b.rng.uniform(-.006, .003) for _ in range(n)]
    for i in range(n):
        p, q = d[i], d[(i+1) % n]; z = Vector((0, 0, tops[i])); lo = Vector((0, 0, .03))
        V = [p*r0, q*r0, q*r1+z, p*r1+z, q*(r1-t)+z, p*(r1-t)+z, q*(r0-t)+lo, p*(r0-t)+lo]
        b.mesh(V, [(0,1,2,3), (3,2,4,5), (5,4,6,7)], mat="wood")
        hi, lo = Vector((0, 0, max(tops[i], tops[i-1]))), Vector((0, 0, min(tops[i], tops[i-1])))   # step between staves
        b.mesh([p*r1+hi, p*(r1-t)+hi, p*(r1-t)+lo, p*r1+lo], [(0,1,2,3)[::1 if tops[i] > tops[i-1] else -1]], mat="wood", rnd=.2)
    b.mesh([v*(r0-t+.003) + Vector((0, 0, .034)) for v in d], [tuple(range(n))], mat="wood_dark", rnd=.2)
    for z0, z1 in ((.028, .058), (.138, .17)):
        f = lambda z: r0 + (r1-r0)*z/h
        b.lathe([(f(z0)-.003, z0), (f(z0)+.009, z0), (f(z1)+.009, z1), (f(z1)-.003, z1)], mat="iron", n=n, rnd=.35)
    for x in (-1, 1): b.box((.02, .038, .05), (x*(r1+.004), 0, h-.012), mat="iron", rnd=.6)
    R = r1 + .004; a = math.radians(58)
    b.tube([(-R*math.cos(math.pi*i/6), -.105*math.sin(math.pi*i/6)*math.sin(a), h+.002+.1*math.sin(math.pi*i/6)*math.cos(a)) for i in range(7)], .0125, n=5, mat="iron", rnd=.9)

# ---- scatter
@prop("Rubble", sharp=25)
def rubble(b):
    b.box((.26, .19, .15), (-.1, .08, .066), (10, -7, 24), mat="stone", bevel=.018, jitter=.014, rnd=.6)
    b.box((.2, .15, .13), (.19, -.06, .055), (-8, 13, -38), mat="stone", bevel=.016, jitter=.014, rnd=.85)
    b.rock((.2, .17, .13), (.12, .22, .055), mat="stone", sub=1, rnd=.3)
    b.rock((.19, .15, .12), (-.2, -.17, .05), (0, 0, 30), mat="stone_dark", sub=1, rnd=.7)
    b.box((.15, .12, .08), (-.02, -.12, .036), (6, 4, 55), mat="stone_light", jitter=.016, rnd=.4)
    b.box((.13, .1, .07), (-.33, .16, .03), (0, 8, -20), mat="stone", jitter=.014, rnd=.2)
    b.box((.12, .09, .06), (.36, .2, .026), (5, 0, 40), mat="stone_light", jitter=.012, rnd=.2)
    for i in range(15):
        a = i*2.4 + b.rng.uniform(-.3, .3); d = .2 + .25*math.sqrt((i+.5)/15); s = b.rng.uniform(.05, .1)
        b.rock((s, s*.85, s*.7), (d*math.cos(a), d*math.sin(a), s*.26), (0, 0, b.rng.uniform(0, 360)), mat=("stone", "stone_dark", "stone_light")[i % 3])

    b.warp(range(len(b.verts)), lambda v: (v.x, v.y, max(v.z, 0)))

def long_bone(b, x, y, z, L, yaw, pitch=0):
    s = len(b.verts); r = .017
    b.tube([(-L/2, 0, 0), (-L/2+.022, 0, 0), (-L/2+.065, 0, .002), (L/2-.065, 0, .002), (L/2-.022, 0, 0), (L/2, 0, 0)], [.02, .034, r, r, .034, .02], n=5, mat="bone", rnd=b.rng.uniform(.4, 1))
    b.warp(range(s, len(b.verts)), lambda v: (v.x + (.016*min(1, abs(v.y)/.02) - .012)*(1 if v.x > 0 else -1)*(abs(v.x) > L/2-.03), v.y*(1.35 if abs(v.x) > L/2-.05 else 1), v.z))
    place(b, s, (x, y, z), (0, pitch, yaw))

@prop("Bones", sharp=50)
def bones(b):
    s = len(b.verts)
    ids = b.rock((.17, .2, .15), (0, .025, .112), mat="bone", sub=2, rough=.05, rnd=.75)
    b.warp(ids, lambda v: (v.x*(.86 if v.y < -.03 else 1), max(v.y, -.066), max(v.z, .05)))
    b.box((.105, .07, .062), (0, -.052, .043), mat="bone", taper=(1.2, 1.1), rnd=.65)          # upper jaw
    for x in (-1, 1): b.prism([(.027*math.cos(t*math.pi/3+.4*x), .027*math.sin(t*math.pi/3+.4*x)) for t in range(6)], .03, (x*.036, -.06, .1), mat="coal", rnd=0, skip="+y")
    b.prism([(-.013, 0), (.013, 0), (0, .03)], .02, (0, -.083, .05), mat="coal", rnd=0, skip="+y")
    for x in (-.026, 0, .026): b.box((.006, .012, .024), (x, -.084, .022), mat="coal", rnd=.1, skip="+y")
    place(b, s, (-.14, -.12, -.008), (0, 0, 28), 1.12)
    long_bone(b, .16, -.31, .035, .42, 14)
    long_bone(b, .27, -.09, .035, .38, -38)
    long_bone(b, -.27, .24, .035, .38, 62)
    for i in range(4):                                                                        # rib cage remains
        y = .12 + i*.075; w = .15 - .012*i
        b.tube([(.03, y, .03), (.05+w*.35, y+.012, .1-.008*i), (.05+w, y+.02, .085-.008*i), (.07+w*1.35, y+.03, .008)], [.018, .016, .014, .008], n=4, mat="bone", rnd=.3+.2*i)
    for i in range(5): b.box((.05, .045, .045), (.022+b.rng.uniform(-.006, .006), .085+i*.075, .0225), (0, 0, b.rng.uniform(-12, 12)), mat="bone", rnd=.2+.15*i, taper=(.7, .8), skip="-z")

# ---- table dressing
def book(b, w, d, h, loc, yaw, mat, bands=2, rnd=.5):
    """Lying closed, spine at -Y. loc: center of the bottom."""
    s = len(b.verts); t = .011
    b.box((w-.02, d-.02, h-2*t+.002), (0, -.002, h/2), mat="paper", rnd=.7, skip="-z +z -y")
    for z in (t/2, h-t/2): b.box((w, d-.012, t), (0, .006, z), mat=mat, rnd=rnd)
    b.prism([(-h/2, 0), (-h*.36, .02), (h*.36, .02), (h/2, 0)], w-.001, mat=mat, rnd=min(1, rnd+.25))
    for i in range(len(b.verts)-8, len(b.verts)):         # stand the spine profile up along the back edge
        v = b.verts[i]; b.verts[i] = Vector((-v.y, -d/2+.013-v.z, h/2+v.x))
    for i in range(bands):
        x = (i-(bands-1)/2)*w*.55
        b.box((.018, .014, h*.86), (x, -d/2-.006, h/2), mat="gold", rnd=.6, skip="+y")
    place(b, s, loc, (0, 0, yaw))

@prop("Books_Pile")
def books(b):
    z = 0
    for w, d, h, x, y, yaw, m, n, r in ((.27, .2, .06, 0, 0, 4, "leather", 2, .4), (.25, .185, .046, .006, .004, -9, "cloth_blue", 2, .5),
                                        (.235, .175, .055, -.008, 0, 14, "cloth_red", 2, .4), (.2, .15, .04, .008, .004, -22, "cloth_green", 2, .6)):
        book(b, w, d, h, (x, y, z), yaw, m, n, r); z += h - .0005
    book(b, .14, .105, .036, (-.01, .008, z), 24, "leather", 1, .9)

def mug(b, r, h, loc, rot, yaw, body, n=8, bands=2, bottom=True):
    s = len(b.verts)
    b.lathe([(0, 0)]*bottom + [(r, 0), (r*.88, h), (r*.88-.012, h), (r*.88-.012, h*.72), (0, h*.72)], mat=body, n=n, rnd=.5)
    for z in (h*.8, h*.16)[:bands]: b.lathe([(r*(1-.12*z/h)-.002, z-.009), (r*(1-.12*z/h)+.006, z-.006), (r*(1-.12*z/h)+.005, z+.007), (r*(1-.12*z/h)-.003, z+.009)], mat="iron", n=n, rnd=.5)
    b.tube([(r*.88, 0, h*.8), (r+.032, 0, h*.76), (r+.034, 0, h*.3), (r*.92, 0, h*.22)], .0125, n=4, mat=body, rnd=.9, caps=False)
    place(b, s, rot=(0, 0, yaw)); place(b, s, loc, rot)

@prop("Plates_Mugs")
def plates(b):
    plate = [(0, .004), (.055, 0), (.105, .017), (.1, .024), (.062, .012), (0, .012)]
    b.lathe(plate[1:5], (-.09, -.03, 0), mat="ceramic", n=12, rnd=.3)
    b.lathe([(r*.94, z) for r, z in [(.09, .01)] + plate[2:]], (-.086, -.026, .012), mat="ceramic", n=12, rnd=.95)
    b.rock((.12, .075, .06), (-.1, -.01, .046), (0, 0, 25), mat="wood_light", sub=1, rough=.03, rnd=.35)
    b.prism([(-.035, 0), (.035, 0), (.035, .035)], .035, (-.065, -.075, .023), (0, 0, -20), mat="glass_warm", rnd=.8)
    mug(b, .045, .125, (.09, .075, 0), (0, 0, 0), 20, "wood", bottom=False)
    mug(b, .043, .115, (.09, -.02, .046), (90, 0, 25), 100, "wood_light", bands=1)
