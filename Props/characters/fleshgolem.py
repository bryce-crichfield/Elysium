"""Flesh golem: a hunched brute sewn together from several bodies. One huge shackled arm, one rotted to the bone."""
from rig import *
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform
from skeletonwarrior import BONE, OLD, VOID, EYE, RUST, CLOTH, RAG, ease, sheet, ball, long_bone, wrap

SKIN = material("flg_skin", "wax", "6A705A", "8E9276")         # the torso
GRAFT = material("flg_graft", "wax", "A09678", "C4B896")       # the pale patches
PALE = material("flg_pale", "wax", "8C8672", "B0A88E")         # head, one leg
BRUISE = material("flg_bruise", "wax", "5E4A58", "80687A")     # the bone arm's stump, patches
DARK = material("flg_dark", "wax", "4B5648", "69745E")         # the huge arm
RAW = material("flg_raw", "wax", "5A2420", "7E3A32")           # torn edges
LIP = material("flg_lip", "wax", "4A3C40", "685658")
THREAD = material("flg_thread", "leather", "1E1614", "30241F")
CLAW = material("flg_claw", "bone", "3A3228", "5C5040")
BELT = material("flg_belt", "leather", "33241B", "4E3828")
BREECH = material("flg_breech", "burlap", "4A3B2E", "655240")

TAU = 2*math.pi

# ---- flesh: one smooth surface, cut by planes into differently colored pieces, and sewn along the cuts
class Skin:
    """The surface of some faces already added, for laying things on them with their weights."""
    def __init__(self, b, *ranges):
        self.b, self.f = b, [f for r in ranges for f in (b.faces[i] for i in r)]
        self.tree = BVHTree.FromPolygons(b.verts, self.f)
    def weight(self, v):
        p, _, i, _ = self.tree.find_nearest(v); f = self.f[i][:3]; q = [self.b.verts[j] for j in f]; w = {}
        k = barycentric_transform(p, *q, Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))
        for j, x in zip(f, k):
            for n, y in self.b.w[j].items(): w[n] = w.get(n, 0) + max(x, 0)*y
        return w
    def near(self, v): p, n, _, _ = self.tree.find_nearest(Vector(v)); return p, n
    def ray(self, o, d):
        p, n, _, _ = self.tree.ray_cast(Vector(o), Vector(d).normalized()); assert p, f"nothing at {o} along {d}"; return p, n

def flesh(b, parts, tris, mat, cuts=(), voxel=.016, **k):
    """A blob; each cut (point, normal, mat) recolors what lies on the normal's side. Returns its faces and the cut loops."""
    k["rnd"] = .5; v0, f0 = len(b.verts), len(b.faces); b.blob(parts, voxel=voxel, tris=tris, mat=mat, **k)
    bm = bmesh.new(); vs = [bm.verts.new(v) for v in b.verts[v0:]]
    for f in b.faces[f0:]: bm.faces.new([vs[i-v0] for i in f])
    for a in (b.verts, b.lp, b.rnd, b.w): del a[v0:]
    for a in (b.faces, b.mats, b.parts): del a[f0:]
    loops = []
    for co, no, _ in cuts:
        r = bmesh.ops.bisect_plane(bm, geom=bm.verts[:]+bm.edges[:]+bm.faces[:], dist=.004, plane_co=co, plane_no=no)
        es = [e for e in r["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]; link = {}
        for e in es:
            p, q = e.verts
            for x, y in ((p, q), (q, p)): link.setdefault(x, []).append(y)
        at = next(iter(link)); path = [at]; seen = {at}
        while True:
            nxt = [x for x in link[at] if x not in seen]
            if not nxt: break
            at = nxt[0]; seen.add(at); path.append(at)
        loops.append([v.co.copy() for v in path])
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    bm.normal_update(); mats = []
    for f in bm.faces:
        m = mat; c = f.calc_center_median()
        for co, no, q in cuts:
            if (c-Vector(co)).dot(Vector(no)) > 0: m = q
        mats.append(m)
    k.pop("smooth", 0); b._add(bm, (0, 0, 0), (0, 0, 0), mat, **k); b.mats[f0:] = mats
    return range(f0, len(b.faces)), loops

def sew(b, skin, path, gap=.055, size=.032, closed=False, r=.0065, line=.007):
    """A dark seam along `path` (snapped to the skin) with thick stitches across it."""
    path = [Vector(p) for p in path]; path += path[:1] if closed else []
    at = [0.]
    for p, q in zip(path, path[1:]): at.append(at[-1] + (q-p).length)
    def point(d):
        for i in range(len(path)-1):
            if d <= at[i+1] or i == len(path)-2: return path[i].lerp(path[i+1], (d-at[i])/max(1e-6, at[i+1]-at[i]))
    n = max(2, round(at[-1]/gap)); S = [skin.near(point(at[-1]*i/n)) for i in range(n+1)]
    if line: b.tube([p + m*.001 for p, m in (S[:-1] if closed else S)], line, n=3, mat=THREAD, closed=closed, caps=False, weight=skin.weight)
    for i in range(n):
        p, m = skin.near(point(at[-1]*(i+.5)/n)); t = (S[i+1][0]-S[i][0]).normalized(); s = (m.cross(t) + t*b.rng.uniform(-.35, .35)).normalized()*size*b.rng.uniform(.85, 1.15)
        e = [skin.near(p+s*q)[0] for q in (-1, 1)]
        b.tube([e[0]-m*.003, p+m*.012, e[1]-m*.003], [r*.75, r*1.35, r*.75], n=3, mat=THREAD, caps=False, weight=skin.weight)

def patch(b, skin, c, out, up, pts, mat, lift=.007, **k):
    """A piece of someone else's skin sewn on: outline pts (across, up) around c, dropped onto the skin along -out."""
    out = Vector(out).normalized(); side = Vector(up).cross(out).normalized(); up = out.cross(side); c = Vector(c); n = len(pts)
    def put(x, y, h): p, m = skin.ray(c + side*x + up*y + out*.35, -out); return p + m*h
    rim = [put(x, y, -.004) for x, y in pts]; top = [put(x*.94, y*.94, lift) for x, y in pts]; mid = [put(x*.5, y*.5, lift+.002) for x, y in pts]
    b.mesh(rim+top+mid+[put(0, 0, lift+.003)], [q for i in range(n) for j in [(i+1) % n] for q in ((i, j, n+j, n+i), (n+i, n+j, 2*n+j, 2*n+i), (2*n+i, 2*n+j, 3*n))], mat=mat, rnd=.5, weight=skin.weight)
    sew(b, skin, [put(x*.97, y*.97, lift) for x, y in pts], closed=True, line=0, **k)

# ---- weights
SPINE = ["Hips", "Spine", "Spine1", "Spine2"]

def torso_weight(b):
    J = {n: b.at(n) for n in SPINE}
    def f(v):
        w = {}; left = 1.
        for n in SPINE[:0:-1]: q = left*ease(J[n].z-.06, J[n].z+.06, v.z); w[n] = q; left -= q
        w["Hips"] = left; s = "Left" if v.x > 0 else "Right"; x = abs(v.x)
        neck = ease(1.76, 1.86, v.z)*ease(.15, .08, x)*ease(.16, .06, v.y); arm = .75*ease(.1, .26, x)*ease(1.4, 1.62, v.z)*(1-neck)
        head = neck*ease(1.84, 1.95, v.z)
        w = {n: q*(1-neck-arm) for n, q in w.items()}; w["Neck"] = neck-head; w["Head"] = head
        up = .4*ease(.24, .34, x); w[s+"Shoulder"] = arm*(1-up); w[s+"Arm"] = arm*up; return w
    return f

def leg_weight(v):
    hip = ease(.93, 1.12, v.z); left = ease(-.05, .05, v.x); knee = ease(.72, .57, v.z); foot = ease(.2, .1, v.z); w = {"Hips": hip}
    for s, k in (("Left", left), ("Right", 1-left)):
        k *= 1-hip; w[s+"UpLeg"] = k*(1-knee); w[s+"Leg"] = k*knee*(1-foot); w[s+"Foot"] = k*knee*foot
    return w

def cloth_weight(v, side):
    """side: how far this flap prefers the left thigh (+) or the right (-)."""
    d = .92*ease(1.08, .86, v.z); s = .5 + side + .2*(ease(-.16, .16, v.x)-.5); return {"Hips": 1-d, "LeftUpLeg": d*s, "RightUpLeg": d*(1-s)}

# ---- body
def torso(b):
    P = [((-.09, .02, 1.14), (.09, .02, 1.14), .135, .135), ((.015, -.085, 1.235), (.01, -.075, 1.37), .205, .2), ((-.11, .05, 1.54), (.11, .05, 1.54), .2, .2),
         ((0, .03, 1.74), (0, -.03, 1.9), .115, .09), ((-.05, .17, 1.64), (-.13, .15, 1.7), .19, .18)]
    for x in (-1, 1):
        P += [((x*.09, -.09, 1.575), (x*.2, -.04, 1.62), .105, .1), ((x*.17, .07, 1.36), (x*.24, .09, 1.6), .115, .125), ((x*.07, .1, 1.72), (x*.25, .1, 1.7), .12, .105)]
    F, _ = flesh(b, P, 1070, SKIN, voxel=.02, smooth=5, weight=torso_weight(b)); return F

def lower(b):
    P = [((-.1, .01, 1.1), (.1, .01, 1.1), .155, .155)]
    for x in (-1, 1):
        P += [((x*.135, .005, 1.04), (x*.145, -.005, .7), .145, .108), ((x*.14, -.012, .66), (x*.14, -.02, .62), .1, .095), ((x*.14, .025, .5), (x*.13, .03, .2), .098, .06), ((x*.13, .03, .2), (x*.125, .03, .1), .062, .064)]
    F, _ = flesh(b, P, 850, BREECH, [((0, 0, .475), (.12, 0, -1), PALE)], voxel=.018, weight=leg_weight)
    for i in F:      # the legs came from two different bodies
        if b.mats[i] == PALE and b.verts[b.faces[i][0]].x < 0: b.mats[i] = SKIN
    return F

def hems(b, skin):
    """Torn ends of the breeches, standing a little off the shins."""
    for s in (-1, 1):
        n = 12; T, H = [], []
        for i in range(n):
            a = TAU*i/n; d = Vector((math.cos(a), math.sin(a), 0)); c = Vector((s*.14, .01, 0)); z = .54
            T.append(skin.ray(c+Vector((0, 0, z))+d*.3 if d.x*s > -.5 else c+Vector((0, 0, z)), -d if d.x*s > -.5 else d)[0] + d*.01)
            H.append(Vector((T[-1].x, T[-1].y, 0)) + d*.014 + Vector((0, 0, (.47, .39, .45, .34, .46, .41)[(i+(2 if s > 0 else 0)) % 6])))
        b.mesh(T+H, [(n+i, n+(i+1) % n, (i+1) % n, i) for i in range(n)], mat=BREECH, weight=leg_weight, rnd=.5)

def feet(b):
    for s, side, mat in ((1, "Left", PALE), (-1, "Right", SKIN)):
        P = [((s*.125, .055, .055), (s*.13, .02, .085), .062, .062), ((s*.13, .02, .08), (s*.148, -.13, .05), .06, .058), ((s*.11, -.13, .045), (s*.19, -.12, .04), .045, .04)]
        idx = b.blob(P, voxel=.014, tris=120, mat=mat, bones=[side+"Foot", side+"ToeBase"], soft=.02, rnd=.5)
        b.warp(idx, lambda v: (v.x, v.y, max(v.z, .004)))
        for x, y, r in ((.103, -.235, .036), (.142, -.245, .029), (.174, -.232, .027), (.203, -.21, .025)):
            q = Vector((s*x, y, r)); b.tube([(s*(x*.9+.014), -.135, .045), q+Vector((0, .01, .004)), q+Vector((0, -.026, -.004))], [r*.9, r*1.12, r*.5], n=6, mat=mat, bone=side+"ToeBase", rnd=.5)
            if x < .11: b.box((r*1.2, .03, .012), q+Vector((0, -.018, r*.72)), (18, 0, 0), mat=CLAW, taper=(.8, .8), bone=side+"ToeBase")

def huge_arm(b):
    y = .115; z = 1.67
    P = [((-.27, y-.01, z+.02), (-.34, y, z+.015), .15, .172), ((-.36, y-.035, z+.005), (-.46, y-.035, z), .145, .125), ((-.36, y+.05, z), (-.46, y+.045, z), .125, .11),
         ((-.5, y, z), (-.5, y, z), .13, .13), ((-.56, y+.02, z+.01), (-.67, y+.01, z), .172, .158), ((-.57, y-.05, z), (-.68, y-.035, z), .13, .115), ((-.68, y, z), (-.83, y-.005, z), .135, .1)]
    F, L = flesh(b, P, 640, SKIN, [((-.385, y, z), (-1, .1, .22), DARK)], voxel=.018, bones=["RightShoulder", "RightArm", "RightForeArm"], soft=.045)
    S = Skin(b, F); sew(b, S, L[0], closed=True, gap=.075, size=.042, r=.0085, line=.01)
    k = dict(mat=DARK, rnd=.5); H = lambda x: (-x, .125, 1.655)
    b.loft([(H(.8), .1, .082), (H(.86), .13, .092), (H(.95), .15, .09), (H(1.02), .14, .07), (H(1.045), .09, .04)][::-1], n=10, power=2.6, axis="x", bone="RightHand", **k)
    for f, r in (("Thumb", .054), ("Index", .05), ("Middle", .053), ("Ring", .05), ("Pinky", .042)): finger(b, "Right", f, r, DARK, CLAW, .62)

def finger(b, side, f, r, mat, claw, reach, n=6):
    """Two fleshy joints and a claw that stops `reach` of the way along the rig's very long last joint."""
    c = [f"{side}Hand{f}{i}" for i in range(1, 5)]; p = [b.at(q) for q in c]; d = p[3]-p[2]; w = b.at(side+"Hand"); e = p[2]+d*.32
    b.tube([p[0].lerp(w, .22), p[0], p[0].lerp(p[1], .5), p[1], p[2], e], [r*.9, r*1.12, r*.95, r*1.1, r*1.05, r*.7], n=n, mat=mat, bones=c[:3], soft=.012, rnd=.5)
    down = Vector((0, 0, -1)); b.tube([p[2]+d*.18+Vector((0, 0, r*.35)), p[2]+d*(.3+reach*.3), p[2]+d*reach+down*r*.7], [r*.62, r*.5, 0], n=5, mat=claw, bone=c[2])

def bone_arm(b):
    y = .115; z = 1.67
    P = [((.25, y, z+.01), (.31, y, z), .115, .12), ((.35, y-.025, z), (.44, y-.02, z), .092, .078), ((.36, y+.035, z), (.45, y+.025, z), .08, .072), ((.49, y, z), (.54, y, z), .08, .062)]
    F, L = flesh(b, P, 360, SKIN, [((.335, y, z), (1, -.1, .15), BRUISE), ((.535, y, z), (1, 0, 0), RAW)], bones=["LeftShoulder", "LeftArm", "LeftForeArm"], soft=.04)
    S = Skin(b, F); sew(b, S, L[0], closed=True, gap=.07, size=.036, r=.008, line=.009)
    for i in range(7):      # flesh hanging in points off the bare bones
        a = TAU*(i+.3)/7; e = Vector((0, math.cos(a), math.sin(a))); q = Vector((.545, y, z))
        b.tube([q+e*.054-Vector((.03, 0, 0)), q+e*.06, q+e*(.044+.01*(i % 2))+Vector((.05+.035*(i % 3), 0, 0))], [.02, .022, 0], n=4, mat=BRUISE if i % 3 else RAW, bone="LeftForeArm")
    F, H = b.at("LeftForeArm"), b.at("LeftHand"); k = dict(bone="LeftForeArm")
    long_bone(b, F+Vector((.03, .03, 0)), H+Vector((-.01, .036, 0)), .025, .036, .037, mat=BONE, **k)
    long_bone(b, F+Vector((.03, -.032, .004)), H+Vector((-.01, -.036, 0)), .025, .036, .04, mat=BONE, **k)
    k = dict(bone="LeftHand", mat=BONE)
    b.loft([((H.x-.015, H.y, H.z), .055, .032), ((H.x+.03, H.y, H.z), .078, .038), ((H.x+.07, H.y, H.z-.004), .07, .028)], n=8, axis="x", **k)
    for f in ("Thumb", "Index", "Middle", "Ring", "Pinky"):
        p = [b.at(f"LeftHand{f}{i}") for i in range(1, 5)]; r = .026 if f == "Pinky" else .03
        b.tube([H.lerp(p[0], .25), H.lerp(p[0], .6), p[0]], [r*.8, r*.72, r], n=5, caps=False, **k)
        for i in (0, 1):
            a, c = p[i], p[i+1]; b.tube([a-(c-a)*.12, a.lerp(c, .12), a.lerp(c, .5), a.lerp(c, .92), c+(c-a)*.06], [r*.6, r*1.12, r*.72, r*1.04, r*.6], n=4, mat=BONE, bone=f"LeftHand{f}{i+1}")
        a, c = p[2], p[2]+(p[3]-p[2])*.8; b.tube([a-(c-a)*.08, a.lerp(c, .1), a.lerp(c, .5)+Vector((0, 0, .008)), c-Vector((0, 0, .03))], [r*.6, r*1.05, r*.66, 0], n=4, mat=OLD, bone=f"LeftHand{f}3")

# ---- head: set low and forward
HC, HS = Vector((0, -.055, 1.945)), 1.24

def head(b):
    k = dict(bone="Head"); s0 = len(b.verts)      # modeled around the origin, then placed
    P = [((0, .035, .05), (0, -.025, .06), .112, .105), ((-.05, -.085, .035), (.05, -.085, .035), .042, .042), ((0, -.03, -.03), (0, -.055, -.095), .095, .072), ((-.045, -.09, -.108), (.045, -.09, -.108), .042, .042), ((0, -.115, .0), (0, -.128, -.022), .022, .027)]
    P += [((x*.07, -.075, -.018), (x*.085, -.02, -.01), .034, .03) for x in (-1, 1)] + [((x*.085, -.0, -.08), (x*.06, -.06, -.11), .04, .04) for x in (-1, 1)]
    F, L = flesh(b, P, 560, PALE, [((0, 0, .098), (.12, -.1, 1), SKIN)], voxel=.011, smooth=4, **k)
    S = Skin(b, F); sew(b, S, L[0], closed=True, gap=.055, size=.023, r=.006, line=.006)
    # the live eye: a deep socket with a glow in it
    e, m = S.ray((.05, -.4, .012), (0, 1, 0)); n = 9; R = [S.ray((e.x+.034*math.cos(TAU*i/n), -.4, e.z+.027*math.sin(TAU*i/n)+.3*.034*math.cos(TAU*i/n)), (0, 1, 0))[0] for i in range(n)]
    b.mesh([p+Vector((0, -.002, 0)) for p in R]+[e+Vector((0, -.001, 0))], [(i, (i+1) % n, n) for i in range(n)], mat=VOID, **k)
    b.tube(R, .009, n=4, mat=LIP, closed=True, **k); ball(b, e+Vector((0, -.003, 0)), .018, mat=EYE, rnd=.7, **k)
    b.tube([S.ray((x, -.4, z), (0, 1, 0))[0]+Vector((0, .004, 0)) for x, z in ((.008, .03), (.045, .044), (.09, .06))], [.015, .026, .013], n=5, mat=PALE, rnd=.5, **k)
    # the dead one: sewn shut
    sew(b, S, [S.ray((x, -.4, z), (0, 1, 0))[0] for x, z in ((-.02, .004), (-.05, .0), (-.085, .012))], gap=.02, size=.02, r=.0055, line=.009)
    # mouth: torn wide to one side and sewn at the corner; big lower teeth
    top = [(-.075, -.066), (-.04, -.055), (0, -.052), (.045, -.054), (.085, -.045)]; low = [(-.075, -.07), (-.04, -.09), (0, -.094), (.045, -.09), (.085, -.055)]
    A, C = ([S.ray((x, -.4, z), (0, 1, 0))[0]+Vector((0, -.003, 0)) for x, z in q] for q in (top, low))
    b.mesh(A+C, [(5+i, 6+i, 1+i, i) for i in range(4)], mat=VOID, **k)
    b.tube(A, [.006, .01, .011, .01, .006], n=4, mat=LIP, **k); b.tube(C, [.006, .012, .014, .012, .006], n=4, mat=LIP, **k)
    for i, (x, h) in enumerate(((-.045, .03), (-.02, .022), (.004, .024), (.03, .024), (.056, .036))):
        p, _ = S.ray((x, -.4, -.084), (0, 1, 0)); b.box((.02, .015, h), p+Vector((0, -.006, h*.4)), (4, 0, (-1)**i*5), mat=BONE, taper=(.6, .6), rnd=.8, **k)
    sew(b, S, [S.ray((x, -.4, z), (0, 1, 0))[0] for x, z in ((-.095, -.058), (-.05, -.074))], gap=.02, size=.024, r=.0055, line=0)
    # an ear, and a bolt where the other was
    b.rock((.028, .055, .075), (.112, .02, .02), (0, 12, 15), mat=PALE, rough=.12, rnd=.5, **k)
    b.cyl(.026, .04, (-.118, .015, .015), (0, 90, 0), mat=RUST, n=6, **k); b.cyl(.014, .07, (-.135, .015, .015), (0, 90, 0), mat=RUST, n=6, **k)
    b.warp(range(s0, len(b.verts)), lambda v: HC + v*HS)

# ---- what holds him together
def gear(b, body):
    # belt, laid on whatever is outermost
    n = 20; rows = []
    for dz, h in ((-.034, .0), (-.03, .016), (.03, .016), (.034, .0)):
        rows += [body.ray((1.2*math.cos(TAU*i/n), 1.2*math.sin(TAU*i/n), 1.105+dz), (-math.cos(TAU*i/n), -math.sin(TAU*i/n), 0))[0] + Vector((math.cos(TAU*i/n), math.sin(TAU*i/n), 0))*h for i in range(n)]
    b.mesh(rows, [(j*n+i, j*n+(i+1) % n, (j+1)*n+(i+1) % n, (j+1)*n+i) for j in range(3) for i in range(n)], mat=BELT, weight=body.weight)
    # torn cloth. It follows the thighs: the rig's own cloth bones swing through them when he crouches
    fold = lambda x, t: .014*t*math.sin(x*50)
    front = lambda dy: lambda x, t: (x*(1+.1*t), -.2+dy + .9*x*x + .01*t + fold(x, t), 0, -1)
    back = lambda dy: lambda x, t: (-x*(1+.1*t), .19+dy - .9*x*x - .01*t + fold(x, t), 0, 1)
    left, right = (lambda v: cloth_weight(v, .3)), (lambda v: cloth_weight(v, -.3))
    sheet(b, [-.03, .02, .07, .12], [.56, .45, .57, .62], front(-.008), 1.09, rows=5, weight=left)
    sheet(b, [-.12, -.075, -.03, .02], [.66, .52, .6, .5], front(.004), 1.09, rows=5, weight=right)
    sheet(b, [-.03, .02, .07, .12], [.5, .58, .44, .62], back(.008), 1.09, rows=5, weight=right)
    sheet(b, [-.12, -.07, -.02, .02], [.6, .47, .56, .5], back(-.004), 1.09, rows=5, weight=left)
    # iron collar with a ring
    c = Vector((0, .012, 1.79)); k = dict(bone="Neck", mat=RUST); rot = (22, 0, 0)
    b.lathe([(.138, -.03), (.158, -.03), (.158, .03), (.138, .03), (.138, -.03)], c, rot, n=10, **k)
    # shackle and what is left of its chain
    k = dict(bone="RightForeArm", mat=RUST); q = Vector((-.765, .112, 1.67))
    b.lathe([(.115, -.045), (.146, -.045), (.146, .045), (.115, .045)], q, (0, 90, 0), n=10, **k)
    for y in (-1, 1): b.cyl(.02, .03, q+Vector((0, y*.146, 0)), (90, 0, 0), n=6, **k)
    d = Vector((-.8, .1, .35)).normalized(); p = q+Vector((0, .02, .155))
    for i in range(4): link(b, p + d*.062*i + Vector((0, 0, .004*i)), d, i % 2, broken=i == 3, **k)
    # cemetery railings driven into the hump
    for a, v, L in (((-.13, .2, 1.68), (-.25, .62, .75), .4), ((.02, .22, 1.6), (.12, .85, .5), .3), ((-.2, .17, 1.58), (-.55, .75, .3), .24)):
        a, v = Vector(a), Vector(v).normalized(); e = a+v*L; k = dict(bone="Spine2", mat=RUST)
        b.tube([a, e], .014, n=5, **k); b.tube([e-v*.012, e, e+v*.012], [.02, .026, .02], n=5, **k); b.tube([e+v*.005, e+v*.04, e+v*.12], [.014, .032, 0], n=4, **k)
        s, m = body.ray(e, -v); b.rock((.085, .085, .05), s, tuple(math.degrees(x) for x in m.to_track_quat("Z", "Y").to_euler()), mat=RAW, rough=.3, bone="Spine2")

def link(b, c, d, turn, broken=False, **k):
    d = d.normalized(); u = d.orthogonal().normalized(); v = d.cross(u); u = v if turn else u
    P = [c + d*.043*math.cos(TAU*i/8) + u*.025*math.sin(TAU*i/8) for i in range(8)]
    b.tube(P[2:] if broken else P, .0095, n=4, closed=not broken, **k)

def scars(b, S):
    sew(b, S, [S.ray((x, -1, z), (0, 1, 0))[0] for x, z in ((.0, 1.7), (.015, 1.6), (-.01, 1.5), (.01, 1.4), (-.005, 1.3), (.02, 1.2))], gap=.07, size=.042, r=.0085, line=.01)
    patch(b, S, (.13, 0, 1.56), (.2, -1, .1), (0, 0, 1), [(-.09, .05), (-.01, .085), (.08, .06), (.095, -.03), (.03, -.085), (-.07, -.06)], BRUISE, gap=.065, size=.028, r=.0075)
    patch(b, S, (-.07, 0, 1.36), (-.45, -1, -.1), (0, 0, 1), [(-.08, .06), (.03, .08), (.08, .0), (.04, -.075), (-.06, -.07)], GRAFT, gap=.065, size=.028, r=.0075)
    patch(b, S, (.12, 0, 1.6), (.25, 1, .15), (0, 0, 1), [(-.1, .07), (.02, .1), (.1, .04), (.08, -.09), (-.05, -.11)], GRAFT, gap=.07, size=.03, r=.0075)
    # vertebrae pushing through the back
    for z in (1.24, 1.31, 1.38, 1.45): p, m = S.ray((.0, 1, z), (0, -1, 0)); b.box((.04, .06, .042), p-m*.006, (-12, 0, 0), mat=BONE, taper=(.7, .6), bevel=.007, weight=S.weight)

@character("FleshGolem", skel="Hulk", clips="Hulk", tris=9000)
def flesh_golem(b):
    T = torso(b); W = lower(b); S = Skin(b, T); body = Skin(b, T, W)
    hems(b, Skin(b, W)); feet(b); huge_arm(b); bone_arm(b); head(b); scars(b, S); gear(b, body)
    L = b.at("RightLeg"); wrap(b, L+Vector((-.012, .036, -.41)), (0, 0, 1), "RightLeg", .085, 4, [L+Vector(q) for q in ((-.08, .04, -.33), (-.11, .05, -.37), (-.11, .06, -.42), (-.13, .06, -.46))], width=.05)
