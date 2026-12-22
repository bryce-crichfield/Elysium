"""Skeleton warrior: bare bones with a dark hollow chest, scraps of rusted armor and red cloth."""
from rig import *
from mathutils import Euler

BONE = material("skw_bone", "bone", "9C8D66", "CDBE92")
OLD = material("skw_bone_old", "bone", "75684A", "9C8C64")
VOID = material("skw_void", "cloth_red", "1A1512", "2A211C")
EYE = material("skw_eye", "rune", "7CD0E8", "D0F6FF")
RUST = material("skw_rust", "iron", "4A352B", "74523E")
BLADE = material("skw_blade", "iron", "6C6460", "9A918A")
CLOTH = material("skw_cloth", "cloth_red", "521B1B", "742A27")
RAG = material("skw_rag", "burlap", "6E6048", "90805F")
WOOD = material("skw_wood", "wood", "5C4835", "816748")
PAINT = material("skw_paint", "wood", "5A2A24", "7C3A30")

def ease(lo, hi, x):
    t = max(0, min(1, (x-lo)/(hi-lo))); return t*t*(3-2*t)

def long_bone(b, p0, p1, r, k0, k1, n=6, mat=BONE, **k):
    """A shaft with a swollen, rounded knob at each end; the knobs are centered on p0 and p1."""
    p0, p1 = Vector(p0), Vector(p1); d = p1-p0; L = d.length; d /= L
    at = [(-k0*.8, k0*.5), (0, k0), (k0*1.5, r*1.12), (L*.5, r*.95), (L-k1*1.5, r*1.1), (L, k1), (L+k1*.8, k1*.5)]
    b.tube([p0+d*t for t, _ in at], [q for _, q in at], n=n, mat=mat, **k)

def ball(b, loc, size, mat=BONE, **k):
    b.rock(size if hasattr(size, "__len__") else (size*2,)*3, loc, mat=mat, rough=.04, **k)

# ---- spine
CHAIN = ["Hips", "Spine", "Spine1", "Spine2", "Neck", "Head"]

def spine_weight(b, z):
    w = {}; left = 1.
    for n in CHAIN[:0:-1]:
        j = b.at(n).z; q = left*ease(j-.03, j+.03, z); w[n] = q; left -= q
    w["Hips"] = left; return {n: q for n, q in w.items() if q > .01}

SPINE = [(1.0, .05), (1.1, .048), (1.2, .075), (1.32, .103), (1.42, .09), (1.5, .058), (1.6, .05)]      # z, y

def spine_y(z):
    for (z0, y0), (z1, y1) in zip(SPINE, SPINE[1:]):
        if z <= z1: return y0 + (y1-y0)*(z-z0)/(z1-z0)
    return SPINE[-1][1]

def spine(b):
    zs = [.96+.035*i for i in range(19)]
    b.tube([(0, spine_y(z), z) for z in zs], .02, n=5, mat=OLD, weight=lambda v: spine_weight(b, v.z))
    z = 1.0
    while z < 1.56:
        neck = z > 1.45; r = .03 if neck else .038 - .02*max(0, z-1.1); step = .042 if neck else .05
        y = spine_y(z); w = spine_weight(b, z); tilt = -math.degrees(math.atan2(spine_y(z+.02)-spine_y(z-.02), .04))
        b.lathe([(0, -step*.42), (r, -step*.36), (r*.84, 0), (r, step*.36), (0, step*.42)], (0, y, z), (tilt, 0, 0), mat=BONE, n=6, weight=lambda v: w)
        b.box((.016, .05, .02), (0, y+r+.012, z-.008), (-28, 0, 0), mat=BONE, taper=(.7, .7), weight=lambda v: w)
        if not neck and z < 1.2: b.box((.115, .018, .018), (0, y+.012, z), mat=BONE, weight=lambda v: w)
        z += step

# ---- chest
#       z at the spine, half width, front depth
RIBS = [(1.452, .088, .078), (1.408, .122, .092), (1.362, .144, .1), (1.316, .154, .104), (1.27, .154, .1), (1.224, .142, .09)]

def chest(b):
    k = dict(bone="Spine2")
    with b.mirrored():
        for i, (z, w, d) in enumerate(RIBS):
            pts = []; end = .74 if i == 5 else 1
            for j in range(7):
                t = j/6*end; a = math.pi*t; y = .03 + (.088 if a < math.pi/2 else d)*math.cos(a)
                pts.append((.014 + (w-.014)*math.sin(a)**.75 if 0 < j else .012, y, z - (.05+.008*i)*ease(0, 1, t) - .014*math.sin(a)))
            b.tube(pts, [.013]+[.0155]*5+[.013 if i < 5 else .007], n=5, mat=BONE, **k)
        # collarbone and shoulder blade
        b.tube([(.014, -.068, 1.437), (.075, -.05, 1.468), (.14, .01, 1.487), (.2, .05, 1.49)], [.02, .016, .017, .024], n=6, mat=BONE, bone="LeftShoulder")
        b.prism([(.055, 1.44), (.165, 1.475), (.175, 1.43), (.11, 1.29), (.085, 1.3)], .02, (0, .142, 0), (0, 0, 0), mat=BONE, bevel=.005, bone="LeftShoulder")
        b.tube([(.06, .155, 1.425), (.13, .152, 1.46), (.2, .075, 1.488)], [.01, .014, .02], n=5, mat=BONE, bone="LeftShoulder")
    b.loft([((0, -.062, 1.215), .008, .008), ((0, -.07, 1.25), .018, .013), ((0, -.074, 1.34), .021, .014), ((0, -.066, 1.4), .03, .016), ((0, -.052, 1.45), .036, .016)], n=6, mat=BONE, **k)
    # Faces inward: with back faces culled you look past the near ribs and spine at a dark far wall.
    b.loft([((0, .028, z), w-.017, d-.014) for z, w, d in ((1.445, .07, .07), (1.4, .115, .098), (1.33, .14, .102), (1.26, .146, .102), (1.2, .135, .095))], n=10, mat=VOID, **k)

# ---- pelvis, belt, cloth
def pelvis(b):
    k = dict(bone="Hips")
    p = b.loft([((0, .01, .85), .06, .05), ((0, .012, .9), .108, .078), ((0, .02, .96), .136, .088), ((0, .025, 1.025), .16, .096)], n=16, mat=BONE, caps=False, **k)
    p = [*p, *b.loft([((0, .025, .9), 0, 0), ((0, .025, .93), .1, .05), ((0, .025, 1.016), .143, .08)][::-1], n=16, mat=VOID, **k), *b.loft([((0, .025, 1.016), .143, .08), ((0, .025, 1.025), .16, .096)][::-1], n=16, mat=BONE, caps=False, **k)]
    def cut(v):      # the wings rise at the sides; the bowl is open in front
        if v.z > .985: v.z -= .075*ease(.04, -.05, v.y)*ease(.15, .05, abs(v.x)) + .04*ease(.07, .11, v.y)*ease(.05, .09, abs(v.x))*ease(.14, .1, abs(v.x)) - .03*ease(.07, .14, abs(v.x))
        return v
    b.warp(p, cut)
    b.box((.1, .035, .13), (0, .1, .955), (-8, 0, 0), mat=BONE, taper=(1.2, 1), bevel=.008, **k)
    with b.mirrored(): ball(b, b.at("LeftUpLeg", .012, 0, .005), .05, **k)
    b.loft([((0, .018, .9), .134, .098), ((0, .018, .9), .152, .115), ((0, .018, .945), .155, .118), ((0, .018, .945), .134, .098)], n=14, mat="leather", caps=False, **k)
    b.torus(.034, .009, (.012, -.106, .922), (90, 0, 0), mat=RUST, n=7, m=3, **k)
    b.box((.012, .014, .066), (.012, -.112, .922), (0, 12, 0), mat=RUST, **k)
    b.box((.026, .008, .13), (.07, -.106, .86), (4, 8, 0), mat="leather", weight=lambda v: cloth_weight(v))

def cloth_weight(v, side=0):
    """Hangs from the hips and follows the legs; side = 1 or -1 for a flap that keeps to one leg."""
    d = .9*ease(.93, .74, v.z); s = .5 + side*(.18 + .32*ease(0, .1, side*v.x)) if side else ease(-.07, .07, v.x)
    return {"Hips": 1-d, "LeftUpLeg": d*s, "RightUpLeg": d*(1-s)}

def sheet(b, xs, hems, surface, top, rows=5, thick=.012, mat=CLOTH, **k):
    """Hanging cloth with two sides. surface(x, t) -> (x, y) at t = 0 top..1 hem; hems: hem height per column."""
    n = len(xs); V, F = [], []
    for side in (0, 1):
        for r in range(rows+1):
            for x, h in zip(xs, hems):
                t = r/rows; z = top + (h-top)*t; X, Y, nx, ny = surface(x, (top-z)/(top-min(hems)))
                V.append((X-nx*thick*side, Y-ny*thick*side, z))
    m = n*(rows+1); at = lambda s, r, c: s*m + r*n + c
    for r in range(rows):
        for c in range(n-1):
            F.append((at(0, r, c), at(0, r+1, c), at(0, r+1, c+1), at(0, r, c+1))); F.append((at(1, r, c), at(1, r, c+1), at(1, r+1, c+1), at(1, r+1, c)))
        F.append((at(0, r, 0), at(1, r, 0), at(1, r+1, 0), at(0, r+1, 0))); F.append((at(0, r, n-1), at(0, r+1, n-1), at(1, r+1, n-1), at(1, r, n-1)))
    for c in range(n-1): F.append((at(0, rows, c), at(1, rows, c), at(1, rows, c+1), at(0, rows, c+1)))
    return b.mesh(V, F, mat=mat, **k)

def cloth(b):
    fold = lambda x, t: .012*t*math.sin(x*62)
    front = lambda x, t: (x*(1+.18*t), -.103 + 1.6*x*x - .022*t + fold(x, t), 0, -1)
    back = lambda x, t: (-x*(1+.2*t), .14 - 1.6*x*x + .03*t + fold(x+.03, t), 0, 1)
    # front and back are each torn down the middle into two overlapping flaps
    left, right = (lambda v: cloth_weight(v, 1)), (lambda v: cloth_weight(v, -1))
    sheet(b, [-.02, .01, .04, .07, .1], [.55, .47, .59, .52, .69], lambda x, t: (front(x, t)[0], front(x, t)[1]-.007, 0, -1), .91, rows=4, weight=left)
    sheet(b, [-.105, -.07, -.035, .015], [.68, .56, .63, .6], front, .91, rows=4, weight=right)
    sheet(b, [-.02, .015, .05, .105], [.6, .46, .58, .56], lambda x, t: (back(x, t)[0], back(x, t)[1]+.007, 0, 1), .91, rows=4, weight=right)
    sheet(b, [-.105, -.07, -.035, .02], [.63, .7, .53, .62], back, .91, rows=4, weight=left)
    # one scrap left on the left hip
    hip = lambda y, t: (.158 - 1.5*(y-.02)**2 + .035*t, y, 1, 0)
    sheet(b, [-.045, -.01, .025, .06], [.76, .7, .79, .72], hip, .92, rows=3, weight=cloth_weight)

# ---- limbs
def limbs(b):
    with b.mirrored():
        A, F, H = b.at("LeftArm"), b.at("LeftForeArm"), b.at("LeftHand")
        long_bone(b, A, F-Vector((.004, 0, 0)), .0225, .042, .034, bone="LeftArm")
        ball(b, F+Vector((-.008, -.026, 0)), .025, bone="LeftArm"); ball(b, F+Vector((-.008, .026, 0)), .025, bone="LeftArm")
        long_bone(b, F+Vector((.012, .022, -.002)), H+Vector((-.012, .024, 0)), .0155, .027, .021, n=5, bone="LeftForeArm")
        long_bone(b, F+Vector((.016, -.02, .004)), H+Vector((-.012, -.024, 0)), .0155, .024, .024, n=5, bone="LeftForeArm")
        ball(b, F+Vector((.002, .038, 0)), (.05, .036, .04), bone="LeftForeArm")

        U, K, T = b.at("LeftUpLeg"), b.at("LeftLeg"), b.at("LeftFoot")
        long_bone(b, U+Vector((.022, 0, -.012)), K+Vector((0, 0, .016)), .0275, .046, .04, bone="LeftUpLeg")
        for x in (-.027, .027): ball(b, K+Vector((x, .004, .004)), (.052, .076, .06), bone="LeftUpLeg")
        long_bone(b, K+Vector((-.01, 0, -.026)), T+Vector((-.012, -.004, .012)), .0245, .043, .031, bone="LeftLeg")
        long_bone(b, K+Vector((.036, .014, -.05)), T+Vector((.032, .006, .004)), .0135, .021, .023, n=5, bone="LeftLeg")
        ball(b, K+Vector((0, -.046, .004)), (.054, .034, .062), bone="LeftLeg")
        hand(b); foot(b)

def hand(b):
    w = b.at("LeftHand"); b.loft([((w.x-.014, w.y, w.z), .026, .016), ((w.x+.012, w.y, w.z), .04, .021), ((w.x+.034, w.y, w.z), .036, .016)], n=7, mat=BONE, axis="x", bone="LeftHand")
    for f, y in (("Thumb", -.02), ("Index", -.022), ("Middle", -.006), ("Ring", .01), ("Pinky", .024)):
        p = [b.at(f"LeftHand{f}{i}") for i in range(1, 5)]
        if f != "Thumb": b.tube([(w.x+.022, w.y+y, w.z), p[0].lerp(w, .45) + Vector((0, y*.3, .003)), p[0]], [.012, .01, .014], n=4, mat=BONE, caps=False, bone="LeftHand")
        else: b.tube([(w.x+.01, w.y+y, w.z), p[0]], [.014, .015], n=4, mat=BONE, caps=False, bone="LeftHand")
        for i, (a, c) in enumerate(zip(p, p[1:])):       # knuckled segments, each rigid
            e = c + (c-a)*.25 if i == 2 else c
            b.tube([a-(c-a)*.1, a.lerp(e, .5), e], [.0155, .0115, .0135 if i < 2 else .005], n=4, mat=BONE, bone=f"LeftHand{f}{i+1}")

def foot(b):
    T, O = b.at("LeftFoot"), b.at("LeftToeBase"); k = dict(bone="LeftFoot")
    b.blob([((.098, .078, .036), (.098, .06, .04), .034, .03), ((.098, .05, .045), (.096, 0, .07), .03, .038), ((.1, .02, .095), (.1, .02, .095), .035, .035), ((.08, -.02, .055), (.118, -.015, .045), .028, .024)], voxel=.011, tris=110, mat=BONE, **k)
    for i, (x0, x1, y1) in enumerate(((.07, .05, -.11), (.088, .078, -.118), (.104, .106, -.11), (.12, .134, -.095))):
        r = .019 if i == 0 else .015
        b.tube([(x0, -.02, .05), (x0*.5+x1*.5, -.065, .036), (x1, y1, .02)], [r, r*.9, r*1.2], n=4, mat=BONE, **k)
        d = Vector((x1-x0, -.09, 0)).normalized(); p = Vector((x1, y1, .02)); L = .085 if i == 0 else .078 - .01*i
        b.tube([p-d*.012, p+d*.01, p+d*L*.5+Vector((0, 0, .006)), p+d*L*.72, p+d*L+Vector((0, 0, -.012))], [r*.8, r*1.2, r*.9, r*1.05, r*.3], n=4, mat=BONE, bone="LeftToeBase")

# ---- head
def skull(b):
    k = dict(bone="Head")
    s = b.blob([((0, .0, 1.712), (0, .065, 1.715), .113, .112), ((0, .06, 1.655), (0, -.02, 1.64), .068, .07), ((0, -.055, 1.65), (0, -.076, 1.6), .066, .046), ((-.06, -.075, 1.69), (.06, -.075, 1.69), .03, .03)]
               + [((x*.045, -.082, 1.618), (x*.1, -.005, 1.638), .026, .022) for x in (-1, 1)], voxel=.011, tris=430, smooth=4, mat=BONE, **k)
    front = [b.verts[i].copy() for i in s if b.verts[i].y < .02]
    def surf(x, z):
        q = sorted(((v.x-x)**2 + (v.z-z)**2, v.y) for v in front)[:6]; W = [1/(d+1e-5) for d, _ in q]
        return sum(w*y for w, (_, y) in zip(W, q))/sum(W)
    def ring(cx, cz, rx, rz, slant, n):
        R = []
        for i in range(n):
            a = 2*math.pi*(i+.5)/n; x = cx + rx*math.cos(a); z = cz + rz*math.sin(a)*(1 if math.sin(a) < 0 else .85) + slant*(x-cx)*(math.sin(a) > -.3)
            R.append((x, z))
        return R
    holes = [(ring(.05, 1.648, .036, .034, .38, 10), .05, 1.648, .042)]
    def cup(R, cx, cz, deep):
        n = len(R); V = [(x, surf(x, z)-.003, z) for x, z in R]; yc = min(v[1] for v in V)
        V += [(cx+(x-cx)*.8, surf(x, z)+deep*.6, cz+(z-cz)*.8) for x, z in R] + [(cx, yc+deep*1.5, cz)]
        b.mesh(V, [f for i in range(n) for f in ((i, (i+1) % n, n+(i+1) % n, n+i), (n+i, n+(i+1) % n, 2*n))], mat=VOID, **k); return V[:n], yc
    nose = [(0, 1.642), (-.016, 1.615), (-.028, 1.586), (-.012, 1.577), (0, 1.588), (.012, 1.577), (.028, 1.586), (.016, 1.615)]
    with b.mirrored():
        for R, cx, cz, deep in holes:
            rim, yc = cup(R, cx, cz, deep)
            b.tube(rim, .0095, n=4, mat=BONE, closed=True, **k)
            ball(b, (cx-.004, yc+.024, cz-.001), .0145, mat=EYE, rnd=.7, **k)
        b.tube([(.012, -.119, 1.672), (.04, -.12, 1.682), (.08, -.088, 1.706), (.106, -.045, 1.7)], [.011, .018, .018, .009], n=6, mat=BONE, **k)     # scowling brow
        b.tube([(.03, -.115, 1.6), (.066, -.092, 1.612), (.1, -.045, 1.628), (.112, .012, 1.638)], [.012, .018, .015, .011], n=6, mat=BONE, **k)     # cheekbone
    cup(nose, 0, 1.606, .02)
    def dig(v):
        for cx, rx, cz, rz in ((.05, .034, 1.65, .034), (-.05, .034, 1.65, .034), (0, .027, 1.606, .037)):
            if v.y < 0 and ((v.x-cx)/rx)**2 + ((v.z-cz)/rz)**2 < 1.1: v.y += .075 if cx else .04
        return v
    b.warp(s, dig)
    # mouth: dark behind the teeth, then a separate jaw hanging slightly open
    b.loft([((0, -.055, 1.5), .042, .045), ((0, -.052, 1.585), .046, .055)], n=8, mat=VOID, **k)
    arc = lambda a, R, D: (R*math.sin(a), -.06 - D*math.cos(a))
    for i in range(8):
        a = (i-3.5)*.33; x, y = arc(a, .054, .062); gone = i == 5
        if not gone: b.box((.0165, .014, .03), (x, y, 1.556), (180, 0, math.degrees(a)), mat=BONE, taper=(.72, .7), rnd=.8, **k)
    for i in range(7):
        a = (i-3)*.34; x, y = arc(a, .049, .056)
        if i != 1: b.box((.0155, .013, .028), (x, y, 1.523), (0, 0, math.degrees(a)), mat=BONE, taper=(.72, .7), rnd=.8, **k)
    b.tube([arc(a, .06, .064) + (1.577,) for a in (-1.35, -.8, -.27, .27, .8, 1.35)], .0125, n=5, mat=BONE, **k)     # upper gum
    with b.mirrored():
        b.tube([(0, -.121, 1.493), (.03, -.113, 1.494), (.058, -.078, 1.502), (.078, -.022, 1.518), (.088, .006, 1.56), (.09, .004, 1.615)], [.021, .021, .018, .018, .017, .013], n=6, mat=BONE, **k)
    b.box((.05, .026, .022), (0, -.124, 1.482), mat=BONE, bevel=.006, **k)

def helmet(b):
    k = dict(bone="Head"); s = len(b.verts); c = (0, .034)
    rings = [(.0, .118, .142), (-.004, .138, .164), (.034, .14, .166), (.036, .132, .158), (.075, .115, .137), (.108, .08, .096), (.128, .038, .044), (.133, 0, 0)]
    b.loft([((c[0], c[1], 1.735+z), rx, ry) for z, rx, ry in rings], n=14, mat=RUST, caps=False, **k)
    for x in (-1, 1):      # riveted ribs over the dome
        b.tube([(x*r*1.0, c[1], 1.735+z) for z, r in ((.03, .136), (.075, .12), (.108, .085), (.13, .04), (.137, 0))], .009, n=4, mat=RUST, **k)
    crest = [(-.128, 1.795), (-.122, 1.84), (-.08, 1.868), (-.062, 1.862), (-.042, 1.905), (-.03, 1.955), (.025, 1.985), (.05, 1.945), (.07, 1.982), (.13, 1.96), (.19, 1.905), (.165, 1.88), (.212, 1.845), (.2, 1.77), (.13, 1.79), (.04, 1.84), (-.06, 1.84)]
    b.prism(crest, .02, (0, 0, 0), (0, 0, 90), mat=RUST, bevel=.004, **k)
    def fit(v):
        low = ease(1.86, 1.74, v.z); v.z -= low*.42*max(0, v.y-.0)*.9          # deeper at the nape
        d = (v - Vector((.1, -.05, 1.82))).length; v += (Vector((0, .03, 1.76))-v).normalized()*.02*ease(.075, .0, d)       # dent
        return v
    b.warp(range(s, len(b.verts)), fit)
    b.prism([(-.045, 1.745), (.035, 1.735), (.03, 1.66), (.0, 1.585), (-.03, 1.61), (-.022, 1.65), (-.04, 1.68)], .014, (-.136, .0, 0), (0, 0, 90), mat=RUST, bevel=.004, **k)      # the last cheek plate
    b.warp(range(s, len(b.verts)), lambda v: Euler((math.radians(4), math.radians(-5), 0)).to_matrix() @ (v-Vector((0, .034, 1.74))) + Vector((0, .034, 1.742)))

# ---- armor scraps, rags
def wrap(b, c, axis, bone, r, bands, tail, width=.042):
    """Rags around a limb: overlapping skewed bands and a loose tail."""
    c = Vector(c); d = Vector(axis).normalized(); u = d.orthogonal().normalized(); v = d.cross(u); n = 7
    for q in range(bands):
        o = c + d*width*.8*q; tilt = (.16, -.12, .1, -.18)[q % 4]; bm = []
        for t, g in ((-.55, .82), (-.4, 1.02), (.4, 1.06), (.55, .82)):
            for i in range(n):
                a = 2*math.pi*i/n; g2 = g*(1+.05*math.sin(3*a+q*2)); e = u*math.cos(a)+v*math.sin(a); bm.append(o + d*(width*t + r*tilt*math.cos(a+q)) + e*r*g2)
        b.mesh(bm, [(j*n+i, j*n+(i+1) % n, (j+1)*n+(i+1) % n, (j+1)*n+i) for j in range(3) for i in range(n)], mat=RAG, rnd=.2+.2*(q % 3), bone=bone)
    b.tube(tail, [.008, .02, .017, .004], n=4, mat=RAG, bone=bone)

def scraps(b):
    k = dict(bone="RightArm"); A = b.at("RightArm")
    # lames: shells around the arm, open below
    def lame(x0, x1, r0, r1, lift, mat=RUST, n=9):
        V, F = [], []
        for x, r in ((x0, r0), (x0*.5+x1*.5, (r0+r1)/2+.008), (x1, r1), (x1, r1-.012), (x0, r0-.012)):
            for i in range(n+1):
                a = math.radians(-28+236*i/n); q = r*(1 if i not in (0, n) else 1.04); V.append((A.x-x, A.y+q*1.05*math.cos(a), A.z+lift+q*math.sin(a)))
        m = n+1
        for r in range(5):
            for i in range(n): c = (r+1) % 5; F.append((r*m+i, c*m+i, c*m+i+1, r*m+i+1))
        for i in (0, n): F.append([r*m+i for r in range(5)][::-1 if i else 1])
        b.mesh(V, F, mat=mat, **k)
    lame(-.035, .055, .075, .1, .012); lame(.04, .1, .088, .086, .004); lame(.085, .14, .076, .07, 0)
    b.loft([((A.x+.066, A.y, A.z+.02), 0, 0), ((A.x+.06, A.y, A.z+.02), .05, .05), ((A.x+.035, A.y, A.z+.014), .076, .074)][::-1], n=10, mat=RUST, axis="x", caps=False, **k)
    for y, h, lean in ((-.045, .05, .012), (.005, .085, .03), (.055, .034, .01)):    # spikes; the back one is snapped
        p = Vector((A.x-.012, A.y+y, A.z+.1-.35*abs(y))); b.tube([p, p+Vector((-lean*.4, y*.2, h*.6)), p+Vector((-lean, y*.35, h))], [.019, .012, .002 if h > .04 else .009], n=5, mat=BLADE, **k)
    # strap from the pauldron across the ribs
    path = [(-.165, .03, 1.487), (-.1, -.055, 1.445), (-.03, -.098, 1.375), (.05, -.098, 1.3), (.125, -.055, 1.235), (.168, .03, 1.21), (.12, .12, 1.25), (.03, .162, 1.33), (-.07, .165, 1.42), (-.14, .1, 1.488)]
    s = b.tube(path, .013, n=4, mat="leather", closed=True, bone="Spine2")
    F = b.at("RightForeArm"); wrap(b, F+Vector((-.055, 0, 0)), (-1, 0, 0), "RightForeArm", .047, 4, [F+Vector(q) for q in ((-.1, .03, -.035), (-.105, .045, -.07), (-.095, .05, -.11), (-.11, .06, -.145))])
    L = b.at("LeftLeg"); wrap(b, L+Vector((.008, .004, -.255)), (0, 0, 1), "LeftLeg", .05, 4, [L+Vector(q) for q in ((.04, .03, -.15), (.075, .05, -.18), (.08, .055, -.22), (.1, .06, -.255))])

# ---- gear
def sword(b):
    k = dict(bone="Sword_joint"); P, Q = Vector((-.68, .26, 1.43)), Vector((-.945, -.75, 1.365)); L = (Q-P).length
    d = (Q-P).normalized(); side = d.cross(Vector((0, 0, 1))).normalized(); up = side.cross(d)
    at = lambda s, w=0, h=0: P + d*s + side*w + up*h
    b.tube([at(-.012), at(.004), at(.034), at(.05)], [.014, .03, .03, .016], n=7, mat=RUST, **k)
    b.tube([at(.04), at(.15), at(.285)], [.0165, .0195, .0175], n=7, mat="leather", **k)
    b.tube([at(.268, -.115, .0), at(.283, -.06), at(.287), at(.283, .06), at(.262, .098)], [.02, .015, .019, .015, .012], n=5, mat=RUST, **k)
    #      along, left and right half widths, with notches bitten out of both edges
    st = [(.28, .034, .034), (.36, .037, .037), (.45, .039, .038), (.465, .02, .039), (.485, .04, .039), (.6, .042, .041), (.612, .042, .023), (.632, .042, .042), (.655, .043, .026), (.675, .043, .043), (.79, .045, .044), (.803, .024, .044), (.83, .044, .043), (.93, .04, .042), (.965, .012, .038), (1.0, -.004, .024)]
    V = [p for s, l, r in st for p in (at(s, -l), at(s, (r-l)/2*.4, .0115), at(s, r), at(s, (r-l)/2*.4, -.0115))]; V.append(at(L, 0.008)); n = len(st)
    F = [(4*i+j, 4*i+(j+1) % 4, 4*i+4+(j+1) % 4, 4*i+4+j) for i in range(n-1) for j in range(4)] + [(4*n-4+j, 4*n-4+(j+1) % 4, 4*n) for j in range(4)]
    b.mesh(V, F, mat=BLADE, **k)

def shield(b):
    k = dict(bone="Shield_joint"); cx, cy, R, z = .582, .06, .29, 1.522
    edges = [-.29, -.172, -.058, .058, .174, .29]
    for i, (x0, x1) in enumerate(zip(edges, edges[1:])):
        x0 += .003; x1 -= .003; Y = lambda x, s: s*math.sqrt(max(0, R*R-x*x)) or s*.03; xm = (x0+x1)/2
        a, c = [(x, Y(x, -1)) for x in (x0, xm, x1)], [(x, Y(x, 1)) for x in (x1, xm, x0)]
        if i == 3: a = [(x0, -.13), (x0+.03, -.165), (x0+.05, -.1), (x0+.075, -.18), (x1-.012, -.12), (x1, -.17)]      # split off short
        if i == 4: a = [(x0, -.15), (x0+.03, -.1), (x0+.06, -.135), (x1-.02, -.06), (x1, -.03)]
        b.prism([(x, -y) for x, y in a+c], .026, (cx, cy, z + (.004 if i % 2 else 0)), (90, 0, 0), mat=PAINT if i in (1, 3) else WOOD, **k)
    # rim: broken where the planks are gone, one end bent up
    T = [math.radians(-18+292*i/16) for i in range(17)]
    rim = [Vector((cx+R*math.cos(t), cy+R*math.sin(t), z)) for t in T]; rim[-1] += Vector((.012, -.03, .03)); rim[0] += Vector((.012, 0, -.004))
    b.tube(rim, .02, n=4, mat=RUST, **k)
    b.lathe([(.098, -.004), (.098, .012), (.07, .018), (.062, .04), (.036, .062), (.014, .07), (0, .092)], (cx, cy, z+.012), mat=RUST, n=10, **k)
    for y in (-.17, .19): b.box((.5 if y > 0 else .3, .032, .012), (cx-(0 if y > 0 else .11), cy+y, z+.017), mat=RUST, bevel=.003, **k)
    for x in (-.085, .075):     # arm straps
        b.tube([(cx+x, cy-.055, z), (cx+x, cy-.054, z-.08), (cx+x, cy-.03, z-.122), (cx+x, cy+.022, z-.122), (cx+x, cy+.046, z-.08), (cx+x, cy+.047, z)], .009, n=4, mat="leather", **k)

@character("SkeletonWarrior", skel="Knight", clips="Knight", tris=9000)
def skeleton_warrior(b):
    spine(b); chest(b); pelvis(b); cloth(b); limbs(b)
    skull(b); helmet(b); scraps(b); sword(b); shield(b)
