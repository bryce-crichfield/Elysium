"""HeroKnight: a stout, battered knight in plate over mail, with a blue brush crest and heater shield."""
from rig import *

STEEL = material("hk_steel", "iron", "767B84", "9A9FA6")
TRIM = material("hk_trim", "iron", "474C55", "626872")
MAIL = material("hk_mail", "iron", "33363D", "5A5E67")
BLUE = material("hk_blue", "cloth_blue", "30486E", "48638C")
CREAM = material("hk_cream", "cloth_neutral", "B8AD92", "D6CCB2")
LEATHER = material("hk_leather", "leather", "4A3020", "6E4A30")
VOID = material("hk_void", "mortar", "0E0F13", "17191E")

def plate(g):
    """Iron without its round cells, which show as polka dots on large smooth plates."""
    p = g.warp(5, .07)
    tone = g.step(.36, .64, g.noise((3, 6, 5), 2, p))*.3 + g.noise((9, 34, 34), 1)*.3 + .2
    stain = g.step(.54, .68, g.noise(5, 3, p)); nick = g.contour(g.noise((3, 22, 22), 0, p), 2)*g.step(.54, .62, g.noise(6))
    return tone, [(stain*.5, "75604F"), (nick*.45, .72)]
materials.LOOK[STEEL] = materials.LOOK[TRIM] = (plate, .42)
materials.LOOK[MAIL] = (lambda g: (g.wave(g.x, .02)*g.wave(g.y + g.z, .02)*1.1, []), .3)

ARM_Y, ARM_Z = .051, 1.446
smooth = lambda t: (lambda k: k*k*(3-2*k))(max(0., min(1., t)))

def curve(keys, t):
    """Piecewise linear through [(t, value), ...]; values may be tuples."""
    for (a, p), (c, q) in zip(keys, keys[1:]):
        if t <= c or c == keys[-1][0]:
            k = max(0, min(1, (t-a)/(c-a)))
            return tuple(x + (y-x)*k for x, y in zip(p, q)) if isinstance(p, tuple) else p + (q-p)*k

def ring(z, rx, rf, rb, cy=0., cx=0., n=16, power=2.2, ridge=0.):
    """A horizontal section with its first point at the front; rf/rb: depth in front and behind."""
    out = []
    for i in range(n):
        a = 2*math.pi*i/n; s, c = math.sin(a), math.cos(a); k = (abs(s)**power + abs(c)**power)**(-1/power)
        out.append((cx + s*k*rx, cy - c*k*(rf if c > 0 else rb) - (ridge if i == 0 else 0), z))
    return out

def aring(x, ry, rz, n=12, cy=ARM_Y, cz=ARM_Z, back=0.):
    """A section across the arm; back: extra depth on the elbow side (+Y)."""
    P = [(math.cos(2*math.pi*i/n), math.sin(2*math.pi*i/n)) for i in range(n)]
    return [(x, cy + c*ry + max(0, c)**2*back, cz + s*rz) for c, s in P]

def skin(b, rings, caps=True, **k):
    n = len(rings[0]); vs = [p for r in rings for p in r]
    fs = [(r*n+i, r*n+(i+1) % n, (r+1)*n+(i+1) % n, (r+1)*n+i) for r in range(len(rings)-1) for i in range(n)]
    if caps: fs += [tuple(range(n))[::-1], tuple(range(len(vs)-n, len(vs)))]
    return b.mesh(vs, fs, **k)

def shell(b, P, nu, nv, t=.012, **k):
    """A plate with a rim of depth t and no inner face (the engine draws both sides): P(u, v) is its outer face, with dP/du x dP/dv pointing out."""
    V = lambda u, v: Vector(P(u, v)); e = .02; outer, inner = [], []
    for j in range(nv+1):
        for i in range(nu+1):
            u, v = i/nu, j/nv; p = V(u, v)
            n = (V(min(1, u+e), v)-V(max(0, u-e), v)).cross(V(u, min(1, v+e))-V(u, max(0, v-e))).normalized()
            outer.append(p); inner.append(p - n*t)
    N = len(outer); at = lambda i, j: j*(nu+1)+i; fs = []
    for j in range(nv):
        for i in range(nu):
            fs.append((at(i, j), at(i+1, j), at(i+1, j+1), at(i, j+1)))
    rim = [at(i, 0) for i in range(nu)] + [at(nu, j) for j in range(nv)] + [at(i, nv) for i in range(nu, 0, -1)] + [at(0, j) for j in range(nv, 0, -1)]
    if t: fs += [(c, a, N+a, N+c) for a, c in zip(rim, rim[1:]+rim[:1])]
    return b.mesh(outer + (inner if t else []), fs, **k)

def edge(b, P, v, n, r, mat=TRIM, **k):
    b.tube([P(i/n, v) for i in range(n+1)], r, n=4, mat=mat, **k)

def skirt_weight(spread, z0=.94, drop=.22, most=.92):
    """Cloth below the hips: follows the legs more the lower it hangs, each by its side."""
    def w(v):
        t = smooth((z0-v.z)/drop)*most; s = smooth(.5 + v.x/spread)
        return {"Hips": 1-t, "LeftUpLeg": t*s, "RightUpLeg": t*(1-s)}
    return w

# ---- parts
def helm(b):
    H = dict(bone="Head"); cy = .018
    skin(b, [ring(1.50, .092, .108, .112, cy, n=12), ring(1.70, .108, .125, .13, cy, n=12)], mat=VOID, **H)
    # visor: a prow that juts at the mouth
    skin(b, [ring(1.487, .098, .108, .118, cy, ridge=.012), ring(1.497, .106, .118, .126, cy, ridge=.018), ring(1.55, .118, .14, .138, cy, ridge=.034),
             ring(1.602, .123, .14, .142, cy, ridge=.02), ring(1.61, .117, .132, .136, cy, ridge=.016)], mat=STEEL, rnd=.55, **H)
    # skull, rising to a blunt keel
    skin(b, [ring(1.652, .118, .133, .137, cy, ridge=.008), ring(1.66, .127, .146, .146, cy, ridge=.014), ring(1.688, .127, .145, .148, cy, ridge=.014),
             ring(1.70, .12, .134, .142, cy, ridge=.01), ring(1.745, .108, .118, .13, cy, ridge=.01), ring(1.785, .078, .085, .1, cy+.006, ridge=.006), ring(1.812, .034, .04, .05, cy+.012)], mat=STEEL, rnd=.7, **H)
    # the sight is open at the front only: plates close it from the temples back
    side = lambda u, v: (lambda a: (math.sin(a)*.126, cy - math.cos(a)*(.143 if math.cos(a) > 0 else .146), 1.595 + v*.075))(math.radians(62 + u*236))
    shell(b, side, 10, 1, .012, mat=STEEL, rnd=.45, **H)
    b.prism([(-.013, 1.51), (.013, 1.51), (.016, 1.61), (.01, 1.69), (-.01, 1.69), (-.016, 1.61)], .03, (0, -.143, 0), mat=TRIM, bevel=.004, **H)
    with b.mirrored():
        b.cyl(.026, .02, (.128, .0, 1.633), (0, 90, 0), mat="gold", n=8, bevel=.005, **H)
        for i, a in enumerate((24, 38, 52)):      # breaths
            r = math.radians(a); b.box((.011, .012, .05-.006*i), (math.sin(r)*.121, cy - math.cos(r)*.146, 1.553), (0, 0, a), mat=VOID, **H)
    # brush crest in a steel holder
    top = [(-.085+.031*i, z) for i, z in enumerate((1.755, 1.79, 1.808, 1.815, 1.812, 1.79, 1.76, 1.715, 1.655))]
    tips = [(-.115, 1.80), (-.085, 1.858), (-.04, 1.872), (0, 1.905), (.05, 1.895), (.1, 1.905), (.145, 1.865), (.2, 1.84), (.245, 1.745)]
    b.tube([(0, y, z+.004) for y, z in top[::2]], .02, n=4, mat=TRIM, **H)
    vs, m = [], len(top)
    for x, k, d in ((.017, 0, 0), (.032, .62, 0), (.012, 1, 0), (-.012, 1, 0), (-.032, .62, 0), (-.017, 0, 0)):
        for i, ((y0, z0), (y1, z1)) in enumerate(zip(top, tips)): vs.append((x*(1 if i % 2 else .72), y0+(y1-y0)*k, z0+(z1-z0)*k))
    fs = [(r*m+i, r*m+i+1, (r+1)*m+i+1, (r+1)*m+i) for r in range(5) for i in range(m-1)]
    fs += [tuple(r*m for r in range(6)), tuple(r*m+m-1 for r in range(5, -1, -1))]
    b.mesh(vs, fs, mat=BLUE, rnd=.6, **H)

def torso(b):
    spine = ["Hips", "Spine", "Spine1", "Spine2"]
    skin(b, [ring(*r, n=10) for r in ((.86, .15, .12, .13), (.95, .175, .135, .15), (1.06, .165, .13, .14), (1.18, .165, .13, .145), (1.32, .18, .135, .15), (1.43, .16, .11, .14))],
         mat=MAIL, bones=spine, soft=.03)
    b.loft([((0, .045, 1.42), .085, .085), ((0, .045, 1.485), .078, .08), ((0, .035, 1.56), .075, .08)], n=8, mat=MAIL, bones=["Spine2", "Neck", "Head"], soft=.02)
    # plackart, then the breastplate overlapping it
    skin(b, [ring(1.075, .17, .142, .148), ring(1.085, .178, .152, .156), ring(1.17, .182, .158, .158, ridge=.012), ring(1.26, .19, .16, .16, ridge=.012)], mat=TRIM, rnd=.7, bone="Spine1")
    skin(b, [ring(1.205, .186, .168, .16, ridge=.026), ring(1.215, .198, .18, .17, ridge=.034), ring(1.29, .212, .196, .184, ridge=.05), ring(1.37, .212, .186, .186, ridge=.042),
             ring(1.43, .186, .15, .17, .01, ridge=.016), ring(1.475, .135, .105, .13, .025), ring(1.49, .11, .09, .1, .03)], mat=STEEL, rnd=.62, bone="Spine2")
    skin(b, [ring(1.21, .202, .184, .174, ridge=.036), ring(1.235, .206, .19, .179, ridge=.042)], mat=TRIM, bone="Spine2", caps=False)
    for x, z, a, l in ((-.1, 1.36, 40, .1), (-.075, 1.33, 48, .07)):       # old sword cuts
        b.box((l, .012, .008), (x, -.176, z), (6, a, -14), mat=TRIM, bone="Spine2")
    # gorget
    skin(b, [ring(1.45, .152, .135, .142, .022, ridge=.012), ring(1.462, .15, .134, .14, .022, ridge=.012), ring(1.49, .124, .118, .118, .026, ridge=.008), ring(1.522, .128, .128, .122, .026, ridge=.008), ring(1.53, .12, .12, .114, .026)],
         mat=STEEL, rnd=.3, bone="Spine2")

def hips(b):
    # fauld: three hoops flaring over the hips
    for i, (z, r) in enumerate(((1.0, .185), (.955, .197), (.91, .208))):
        skin(b, [ring(z-.028, r, r*.86, r*.88), ring(z-.02, r+.008, r*.86+.008, r*.88+.008), ring(z+.035, r-.012, r*.86-.012, r*.88-.012)], mat=STEEL, rnd=.3+.2*i, bone="Hips")
    # mail skirt, its hem turned under
    w = skirt_weight(.3); n = 28
    hem = skin(b, [ring(z, r, f, k, n=n) for z, r, f, k in ((.735, .192, .128, .134), (.728, .204, .14, .146), (.77, .206, .15, .156), (.82, .205, .16, .166), (.875, .2, .164, .17), (.93, .19, .155, .165))],
               mat=MAIL, weight=w, caps=False)
    for i in range(2*n): b.verts[hem[i]].z += (-.026, 0, .02, 0)[i % 4]     # dagged edge
    # belt, buckle, pouch
    skin(b, [ring(1.028, .19, .164, .168), ring(1.036, .198, .172, .176), ring(1.07, .194, .17, .172), ring(1.078, .184, .16, .164)], mat=LEATHER, bone="Hips")
    b.torus(.034, .009, (.0, -.19, 1.053), (90, 0, 0), mat="gold", n=8, bone="Hips")
    b.box((.1, .06, .1), (-.17, .125, .99), (0, 0, 50), mat=LEATHER, bevel=.014, bone="Hips")
    b.box((.106, .066, .045), (-.17, .125, 1.02), (0, 0, 50), mat="wood_dark", bevel=.01, bone="Hips")
    # tassets
    with b.mirrored():
        def P(u, v):
            a = math.radians(26 + 62*u); z = .72 + .215*v; r = curve([(0, .236), (.12, .245), (1, .218)], v); low = .035*(2*u-1)**2*(1-v)
            return (math.sin(a)*r, -math.cos(a)*r*(.79 + .07*v), z + low)
        shell(b, P, 5, 3, .014, mat=STEEL, rnd=.45, weight=w); edge(b, P, 0, 5, .009, weight=w)
        for u in (.25, .75): b.box((.026, .02, .07), P(u, .97), (0, 0, 26+62*u), mat=LEATHER, bone="Hips")
    tabard(b)

def tabard(b):
    """Front and back panels. The lozenge and hem are faces of the panel itself, so they bend with it."""
    prof = [(.53, .18), (.75, .206), (.9, .212), (1.0, .189), (1.05, .177)]
    #        height, notch, lozenge half-width
    rows = [(.53, 1, .3), (.565, 1, .3), (.64, .5, .3), (.7, 0, .03), (.785, 0, .56), (.87, 0, .03), (.93, 0, .3), (.985, 0, .3), (1.05, 0, .3)]
    for s in (1, -1):       # front, back
        out = []
        for z, notch, k in rows:
            for x in (-1, -k, 0, k, 1):
                h = z + .07*notch*(1-abs(x)); x *= .088 + .024*smooth((1.0-z)/.45)
                out.append(Vector((s*x, -s*(curve(prof, h) + (0 if s > 0 else .008) - 2.2*x*x), h)))
        inn = [Vector((v.x*.98, v.y + s*.013, v.z)) for v in out]; N = len(out); at = lambda i, j: 5*j+i; m = len(rows)-1
        front = [(at(i, j), at(i+1, j), at(i+1, j+1), at(i, j+1)) for j in range(m) for i in range(4)]
        rim = [at(i, 0) for i in range(4)] + [at(4, j) for j in range(m)] + [at(i, m) for i in range(4, 0, -1)] + [at(0, j) for j in range(m, 0, -1)]
        f0 = len(b.faces)
        b.mesh(out + inn, front + [(c, a, N+a, N+c) for a, c in zip(rim, rim[1:]+rim[:1])], mat=BLUE, rnd=.5, weight=skirt_weight(.9))
        for j, i in [(0, i) for i in range(4)] + [(3, 1), (3, 2), (4, 1), (4, 2)]: b.mats[f0 + j*4 + i] = CREAM

def arms(b):
    with b.mirrored():
        b.limb(["LeftShoulder", "LeftArm", "LeftForeArm", "LeftHand"], [.07, .078, .06, .044], n=8, start=.05, mat=MAIL, rings=3, soft=.025)
        # pauldron: cap and two lames
        def lame(x0, x1, keys, a0, squash=.92):
            def P(u, v):
                a = math.radians(a0 + (180-2*a0)*u); r = curve(keys, v); return (x0 + (x1-x0)*v, ARM_Y + math.cos(a)*r*1.06, ARM_Z + math.sin(a)*r*squash)
            return P
        for k, (P, nv, w) in enumerate((
            (lame(.115, .275, [(0, .085), (.3, .128), (.65, .143), (.92, .142), (1, .15)], -28), 5, {"LeftShoulder": .5, "LeftArm": .5}),
            (lame(.245, .335, [(0, .128), (.8, .124), (1, .132)], -24), 2, {"LeftShoulder": .2, "LeftArm": .8}),
            (lame(.31, .395, [(0, .11), (.8, .103), (1, .111)], -20), 2, {"LeftArm": 1.}))):
            shell(b, P, 8, nv, .014, mat=STEEL, rnd=(.65, .45, .3)[k], weight=lambda v, w=w: w)
            edge(b, P, 1, 8, .008, mat="gold" if k == 0 else TRIM, weight=lambda v, w=w: w)
        # elbow cop with a wing behind
        mid = lambda v: {"LeftArm": .5, "LeftForeArm": .5}; J = .441
        skin(b, [aring(J-.06, .066, .066), aring(J-.045, .076, .074, back=.01), aring(J, .084, .08, back=.035), aring(J+.045, .076, .074, back=.01), aring(J+.06, .064, .064)], mat=STEEL, rnd=.6, weight=mid)
        b.cyl(.052, .016, (J, ARM_Y+.03, ARM_Z+.082), mat="gold", n=8, bevel=.004, weight=mid)
        # vambrace
        skin(b, [aring(.49, .068, .066), aring(.5, .072, .07), aring(.57, .066, .063), aring(.625, .056, .054)], mat=STEEL, rnd=.4, bone="LeftForeArm")
        # gauntlet: bell cuff, hand, back plate and knuckles
        skin(b, [aring(.588, .073, .066), aring(.6, .074, .067), aring(.645, .054, .048), aring(.675, .056, .044)], mat=STEEL, rnd=.7, bone="LeftHand")
        b.tube([aring(.592, .075, .068)[i] for i in range(12)], .007, n=4, closed=True, mat=TRIM, bone="LeftHand")
        b.hand(mat=TRIM, n=4, r=.02, palm=(.108, .042))
        b.box((.085, .112, .022), (.715, ARM_Y+.008, ARM_Z+.026), (0, 4, 0), mat=STEEL, bevel=.007, bone="LeftHand")
        for f in ("Index", "Middle", "Ring", "Pinky"):
            for i, l in ((1, .034),):
                p = b.at(f"LeftHand{f}{i}"); b.box((l, .025, .014), (p.x+.018, p.y, p.z+.017), mat=STEEL, bevel=.004, bone=f"LeftHand{f}{i}")

def legs(b):
    X = .098
    with b.mirrored():
        b.limb(["LeftUpLeg", "LeftLeg", "LeftFoot"], [.098, .072, .05], n=8, mat=MAIL, rings=3, soft=.03)
        S = lambda z, r, f=0, k=0, cy=0: ring(z, r, r+f, r, cy, X, n=12, ridge=k)
        skin(b, [S(.545, .084, .006), S(.555, .09, .01, .006), S(.66, .098, .012, .01), S(.76, .1, .01, .008)], mat=TRIM, rnd=.7, bone="LeftUpLeg")
        knee = lambda v: {"LeftUpLeg": .5, "LeftLeg": .5}
        skin(b, [S(.415, .072, .006), S(.428, .084, .014, .006), S(.485, .088, .036, .02), S(.54, .086, .016, .006), S(.555, .076, .006)], mat=STEEL, rnd=.68, weight=knee)
        b.cyl(.05, .018, (X+.09, .0, .485), (0, 90, 0), mat="gold", n=8, bevel=.005, weight=knee)
        skin(b, [S(.125, .062, .004, 0, .02), S(.137, .068, .006, .004, .02), S(.24, .068, .006, .012, .016), S(.35, .083, .004, .014, .012), S(.415, .08, .008, .008, .004), S(.425, .074, .004, 0, .002)], mat=STEEL, rnd=.42, bone="LeftLeg")
        # sabaton: overlapping lames down the foot
        def foot(y, w, h, lift=0): return [(X + dx*w, y, max(.0, lift + dz*h)) for dx, dz in ((-.92, 0), (.92, 0), (1, .35), (.78, .78), (.34, 1), (-.34, 1), (-.78, .78), (-1, .35))]
        def lames(rows, bone, mat=STEEL, rnd=.5):
            skin(b, [foot(*r) for r in rows][::-1], mat=mat, rnd=rnd, bone=bone)
        lames([(-.035, .066, .135), (.03, .066, .15), (.085, .06, .12), (.105, .042, .07)], "LeftFoot", rnd=.55)
        lames([(-.1, .068, .088), (-.03, .069, .128)], "LeftFoot", rnd=.3)
        lames([(-.15, .066, .07), (-.085, .071, .094)], "LeftToeBase", rnd=.6)
        lames([(-.225, .022, .026), (-.205, .044, .042), (-.145, .068, .076)], "LeftToeBase", rnd=.4)

def sword(b):
    P0, P1 = Vector((-.68, .26, 1.43)), Vector((-.945, -.75, 1.365)); d = (P1-P0).normalized(); N = Vector((0, 0, 1)); N = (N - d*N.dot(d)).normalized(); S = N.cross(d)
    put = lambda idx: b.warp(idx, lambda v: P0 + S*v.x + N*v.y + d*v.z); J = dict(bone="Sword_joint")
    L = (P1-P0).length
    sec = lambda z, w, t: [(0, -t, z), (w, 0, z), (0, t, z), (-w, 0, z)]
    put(skin(b, [sec(.27, .034, .009), sec(.6, .031, .008), sec(L-.12, .025, .007), sec(L, .002, .001)], mat=STEEL, rnd=.9, **J))
    put(b.cyl(.0135, .24, (0, 0, .15), mat=LEATHER, n=6, **J))
    put(b.box((.23, .03, .032), (0, 0, .272), mat=TRIM, bevel=.006, **J))
    for s in (-1, 1): put(b.box((.034, .036, .046), (s*.112, 0, .28), mat="gold", bevel=.007, **J))
    put(b.cyl(.036, .032, (0, 0, .018), (90, 0, 0), mat="gold", n=8, bevel=.007, **J))

def shield(b):
    J = dict(bone="Shield_joint"); cx, y0, y1 = .582, -.24, .45      # -Y is the top edge in every guard pose
    half = [(0, .215), (.3, .225), (.5, .2), (.7, .145), (.86, .078), (1, .006)]
    at = lambda x, y, lift=0: (cx+x, y, 1.572 + lift - 1.05*x*x - .12*max(0, y-.1)**2)
    def F(u, v):
        x = 2*u-1; w = curve(half, v); return at(x*w, y0 + (y1-y0)*v - .018*(1-abs(x))*(1-v))
    nv = 9
    shell(b, F, 6, nv, 0, mat=BLUE, rnd=.5, **J)
    shell(b, lambda u, v: (lambda p: (p[0], p[1], p[2]-.02))(F(1-u, v)), 6, nv, 0, mat="wood_dark", rnd=.6, **J)
    rim = [F(0, j/nv) for j in range(nv+1)] + [F(1, j/nv) for j in range(nv, -1, -1)] + [F(1-i/6, 0) for i in range(1, 6)]
    b.tube([(x, y, z-.008) for x, y, z in rim], .017, n=5, closed=True, mat=STEEL, **J)
    # device: a chevron over a lozenge
    def chev(u, v):
        x = (2*u-1)*.2; return at(x, .04 + abs(x)*.62 + (v-1)*.075, .007)
    shell(b, chev, 6, 1, .01, mat=CREAM, rnd=.5, **J)
    shell(b, lambda u, v: at((u-v)*.05, .175 + (u+v-1)*.062, .007), 2, 2, .01, mat=CREAM, rnd=.5, **J)
    for x, y in ((-.165, -.2), (.165, -.2), (0, -.215), (-.12, .22), (.12, .22)): b.lathe([(.017, -.004), (.013, .012), (0, .016)], at(x, y), mat="gold", n=5, **J)
    for x in (-.06, .06): b.box((.036, .15, .014), (cx+x, ARM_Y, 1.532), mat=LEATHER, **J)
    for x, y, a, l in ((.09, -.1, 35, .12), (-.1, .12, -50, .08)): b.box((l, .009, .006), at(x, y, .004), (0, 0, a), mat=TRIM, **J)

@character("HeroKnight", skel="Knight", clips="Knight", tris=9000)
def heroknight(b):
    torso(b); hips(b); legs(b); arms(b); helm(b); sword(b); shield(b)
