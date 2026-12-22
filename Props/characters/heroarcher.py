"""HeroArcher: a hooded ranger on the Mixamo Archer rig."""
from rig import *
from mathutils import Euler

GREEN = material("ha_green", "cloth_green", "3A4731", "576847")
LINING = material("ha_lining", "cloth_green", "1E261C", "2B3527")
TUNIC = material("ha_tunic", "cloth_neutral", "97895F", "B5A67A")
TROUSER = material("ha_trouser", "cloth_neutral", "35343A", "4A484E")
JERKIN = material("ha_jerkin", "leather", "5A3A26", "7A5236")
STRAP = material("ha_strap", "leather", "38251B", "4E3526")
BOOT = material("ha_boot", "leather", "4C3527", "6A4C36")
CUFF = material("ha_cuff", "leather", "8A6C4A", "AA8A60")
RUST = material("ha_rust", "cloth_red", "8E3E22", "B4552F")
SKIN = material("ha_skin", "wax", "B98562", "D6A27C")
HAIR = material("ha_hair", "leather", "3A241A", "523425")
EYE = material("ha_eye", "wax", "D8D2C2", "ECE6D6")
IRIS = material("ha_iris", "coal", "1C1A1A", "2A2624")
BOW = material("ha_bow", "wood", "6E4526", "93622F")
STRING = material("ha_string", "rope", "C8BC9C", "E2D8BA")

def step(lo, hi, x):
    t = max(0., min(1., (x-lo)/(hi-lo))); return t*t*(3-2*t)

def lerp_table(t, x):
    """Linear interpolation in rows [(x, value...), ...]."""
    if x <= t[0][0]: return t[0][1:]
    for a, c in zip(t, t[1:]):
        if x <= c[0]:
            k = (x-a[0])/(c[0]-a[0]); return [p+(q-p)*k for p, q in zip(a[1:], c[1:])]
    return t[-1][1:]

# z, half width, half depth, center y
TORSO = [(.98, .150, .118, 0), (1.06, .140, .110, 0), (1.14, .132, .104, 0), (1.22, .138, .108, .003), (1.30, .154, .118, .006),
         (1.38, .164, .120, .012), (1.44, .150, .108, .02), (1.485, .112, .09, .026), (1.52, .07, .07, .03)]
SPINE = [("Hips", 1.05), ("Spine", 1.17), ("Spine1", 1.28), ("Spine2", 1.38)]

def torso_w(v):
    for (a, za), (c, zc) in zip(SPINE, SPINE[1:]):
        if v.z <= zc: k = step(za, zc, v.z); return {a: 1-k, c: k}
    return {"Spine2": 1.}

def skirt_w(v):
    t = .92*(1-step(.84, 1.04, v.z)); s = step(-.09, .09, v.x)
    return {"Hips": 1-t, "LeftUpLeg": t*s, "RightUpLeg": t*(1-s)}

def mantle_w(v):
    side = "Left" if v.x > 0 else "Right"; x = abs(v.x)
    up = step(1.33-.13*step(.14, .28, x), 1.47, v.z); arm = step(.09, .23, x)*up; sh = (1-arm)*.7*step(.05, .14, x)*up
    w = {n: q*(1-arm-sh) for n, q in torso_w(v).items()}; w[side+"Arm"] = arm; w[side+"Shoulder"] = sh; return w

def hood_w(v):
    k = step(1.52, 1.60, v.z); return {"Head": k, "Neck": 1-k}

def sweep(b, rings, mat, **k):
    """Skin through rings of equal length (a one-point ring closes to a tip), wound like Builder.loft."""
    vs, idx = [], []
    for r in rings: idx.append(list(range(len(vs), len(vs)+len(r)))); vs += r
    fs = []; n = max(map(len, rings))
    for a, c in zip(idx, idx[1:]):
        for i in range(n):
            j = (i+1) % n
            fs.append((a[0], c[j], c[i]) if len(a) == 1 else (a[i], a[j], c[0]) if len(c) == 1 else (a[i], a[j], c[j], c[i]))
    return b.mesh(vs, fs, mat=mat, **k)

def ring_z(c, rx, ry, n, dz=lambda y, i: 0, power=2, grow=lambda a, i: 1):
    r = []
    for i in range(n):
        a = 2*math.pi*(i+.5)/n; u, v = math.cos(a), math.sin(a); s = (abs(u)**power + abs(v)**power)**(-1/power)*grow(a, i)
        r.append((c[0]+u*s*rx, c[1]+v*s*ry, c[2]+dz(c[1]+v*s*ry, i)))
    return r

def ring_y(c, rx, rz, n, peak=0, lean=0, power=2):
    """Section across Y, listed toward +Y. peak lifts the top to a ridge, lean pushes the top forward."""
    r = []
    for i in range(n):
        a = 2*math.pi*i/n; u, v = math.sin(a), math.cos(a); s = (abs(u)**power + abs(v)**power)**(-1/power)
        z = v*s*rz + peak*max(0, v)**5; r.append((c[0]+u*s*rx, c[1]-lean*z/max(rz, .01), c[2]+z))
    return r

def ribbon(b, pts, outs, width, thick, mat, closed=False, **k):
    """A flat strap along pts; outs = outward normals."""
    P = [Vector(p) for p in pts]; n = len(P); vs, fs = [], []
    for i in range(n):
        t = (P[(i+1) % n]-P[i-1]) if closed else P[min(i+1, n-1)]-P[max(i-1, 0)]
        o = Vector(outs[i]).normalized(); s = t.normalized().cross(o).normalized(); w = width[i] if hasattr(width, "__len__") else width
        for u, h in ((-1, 0), (1, 0), (1, 1), (-1, 1)): vs.append(P[i] + s*u*w/2 + o*(h*thick))
    for i in range(n if closed else n-1):
        j = (i+1) % n
        for e in range(4): f = (e+1) % 4; fs.append((i*4+e, i*4+f, j*4+f, j*4+e))
    if not closed: fs += [(3, 2, 1, 0), tuple((n-1)*4+q for q in range(4))]
    return b.mesh(vs, [f[::-1] for f in fs], mat=mat, **k)

def arrow(b, nock, tip, fletch, r=.006, head=True, **k):
    """Shaft, three vanes near the nock and, if head, a broad point."""
    a, c = Vector(nock), Vector(tip); d = (c-a).normalized(); u = d.orthogonal().normalized(); v = d.cross(u)
    b.tube([a, c], r, n=5, mat="wood_light", **k)
    for i in range(3):
        o = u*math.cos(2.094*i) + v*math.sin(2.094*i); s = d.cross(o)*.0035; vs = []
        for q in (-s, s): vs += [a+d*.012+q, a+d*.125+q, a+d*.10+o*.030+q, a-d*.006+o*.034+q]
        b.mesh(vs, [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], mat=fletch, **k)
    if head: b.tube([c-d*.01, c+d*.012, c+d*.075], [.006, .019, 0], n=4, mat="iron", **k)

def head(b):
    H = dict(bone="Head")
    e = b.at("LeftEye"); z = e.z + .012
    parts = [((0, -.005, z+.03), (0, .01, z+.025), .088, .088), ((0, -.04, z-.035), (0, -.074, z-.072), .062, .031),
             ((-.045, -.03, z-.04), (-.02, -.07, z-.07), .035, .028), ((.045, -.03, z-.04), (.02, -.07, z-.07), .035, .028),
             ((-.046, -.062, z-.018), (-.046, -.062, z-.018), .026, .026), ((.046, -.062, z-.018), (.046, -.062, z-.018), .026, .026),
             ((-.05, -.074, z+.024), (.05, -.074, z+.024), .02, .02), ((0, -.09, z+.014), (0, -.118, z-.024), .011, .0165),
             ((-.018, -.094, z-.048), (.018, -.094, z-.048), .012, .012)]
    b.blob(parts, voxel=.0075, tris=800, smooth=3, mat=SKIN, rnd=.5, **H)
    b.tube([(0, .03, 1.44), (0, .025, 1.54), (0, .005, 1.62)], [.062, .058, .06], n=8, mat=SKIN, bones=["Neck", "Head"])
    with b.mirrored():
        b.rock((.027, .016, .019), (.036, -.086, z), mat=EYE, sub=2, rough=0, **H)
        b.rock((.013, .01, .017), (.034, -.0935, z), mat=IRIS, sub=1, rough=0, **H)
        b.box((.046, .016, .013), (.037, -.097, z+.023), rot=(0, -12, 12), mat=HAIR, taper=(.8, .7), **H)
        b.tube([(.055, -.055, z+.085), (.074, -.075, z+.045), (.080, -.066, z-.005), (.077, -.05, z-.045)], [.016, .02, .015, 0], n=5, mat=HAIR, **H)
    b.box((.042, .012, .007), (0, -.1045, z-.05), mat=STRAP, **H)                                     # mouth
    b.tube([(-.02, -.09, z-.066), (0, -.102, z-.076), (0, -.092, z-.107)], [.012, .02, 0], n=5, mat=HAIR, **H)    # goatee
    b.tube([(.06, -.06, z+.1), (.01, -.10, z+.085), (-.035, -.105, z+.05)], [.018, .022, 0], n=5, mat=HAIR, **H)  # forelock

def hood(b):
    n = 16
    inner = [ring_y((0, .03, 1.69), .085, .10, n), ring_y((0, -.04, 1.685), .108, .125, n, .012), ring_y((0, -.120, 1.678), .102, .120, n, .036, -.012)]
    outer = [inner[-1], ring_y((0, -.131, 1.678), .114, .133, n, .046, -.012), ring_y((0, -.10, 1.68), .131, .147, n, .046, -.006), ring_y((0, -.035, 1.685), .147, .162, n, .050),
             ring_y((0, .05, 1.69), .145, .158, n, .056), ring_y((0, .12, 1.705), .112, .134, n, .050), ring_y((0, .18, 1.735), .070, .090, n, .036),
             ring_y((0, .245, 1.745), .036, .046, n, .014), ring_y((0, .30, 1.715), .020, .024, n), [(0, .345, 1.655)]]
    sweep(b, inner, LINING, weight=hood_w); sweep(b, outer, GREEN, weight=hood_w, rnd=.45)

def mantle(b):
    n = 32; ragged = [0, -.032, -.008, -.045, .006, -.026, -.05]
    def hem(k, rag=0):
        def dz(y, i):
            f = step(.066, .155, abs(y-.045))      # flat over the arm; front and back hang
            return -k*f*(.27 if y > .045 else .17) + rag*ragged[i*3 % 7]*(.35+.65*f)
        return dz
    grow = lambda a, i: 1 + .035*(i % 2)
    R = [ring_z((0, .028, 1.55), .085, .085, n), ring_z((0, .028, 1.528), .135, .120, n, hem(.12)), ring_z((0, .028, 1.526), .200, .150, n, hem(.42), 2.3, grow),
         ring_z((0, .028, 1.526), .262, .172, n, hem(.75), 2.5, grow), ring_z((0, .028, 1.520), .325, .184, n, hem(1.05, 1.35), 2.6, grow)]
    lip = [(x*.965, (y-.028)*.95+.028, z+.004) for x, y, z in R[-1]]
    sweep(b, R[::-1], GREEN, weight=mantle_w, rnd=.6); sweep(b, [lip, R[-1]], LINING, weight=mantle_w)
    # scarf: two fat rolls and a tail on the chest
    sw = lambda v: {"Neck": step(1.47, 1.55, v.z), "Spine2": 1-step(1.47, 1.55, v.z)}
    for z, rx, ry, r, tilt in ((1.525, .108, .105, .030, .10), (1.562, .092, .094, .026, -.12)):
        b.tube([(rx*math.cos(t), .012+ry*math.sin(t), z+.03*math.sin(t)+tilt*rx*math.cos(t)) for t in [2*math.pi*i/14 for i in range(14)]], r, n=6, mat=RUST, closed=True, weight=sw, rnd=.5)
    b.rock((.06, .05, .055), (.055, -.105, 1.50), mat=RUST, rough=.1, weight=sw)
    for x, w, zs in ((.05, .062, 1.24), (.092, .048, 1.31)):
        P = [(x, -.128, 1.495), (x+.004, -.158, 1.43), (x+.008, -.166, 1.35), (x+.014, -.150, zs)]
        ribbon(b, P, [(0, -1, .3), (.1, -1, .2), (.1, -1, 0), (.1, -1, 0)], [w*.6, w, w*1.05, w*.9], .012, RUST, weight=torso_w)

def torso(b):
    b.loft([((0, cy, z), rx, ry) for z, rx, ry, cy in TORSO], n=16, power=2.3, mat=JERKIN, weight=torso_w)
    def loop(z0, amp, width, off, mat):
        P, O = [], []
        for i in range(20):
            a = 2*math.pi*i/20; z = z0+amp*math.cos(a); rx, ry, cy = lerp_table(TORSO, z)
            u, v = math.cos(a), math.sin(a); s = (abs(u)**2.3+abs(v)**2.3)**(-1/2.3)
            P.append((u*s*(rx+off), cy+v*s*(ry+off), z)); O.append((u/rx, v/ry, 0))
        ribbon(b, P, O, width, .014, mat, closed=True, weight=torso_w)
    loop(1.235, .125, .040, .000, STRAP); loop(1.225, -.135, .046, .006, STRAP)
    b.box((.055, .018, .05), (0, -.128, 1.232), mat="gold", bevel=.006, weight=torso_w)
    # belt
    for z0, h, o, m in ((1.045, .052, .016, STRAP),):
        sweep(b, [ring_z((0, 0, z), .146+q, .115+q, 18, power=2.2) for z, q in ((z0-h/2, 0), (z0-h/2, o), (z0+h/2, o), (z0+h/2, -.01))], m, weight=torso_w)
    b.box((.062, .02, .062), (0, -.134, 1.045), mat="gold", bevel=.007, bone="Hips"); b.box((.032, .012, .032), (0, -.144, 1.045), mat=STRAP, bone="Hips")

def skirt(b):
    def layer(rows, n, dz, mat):
        R = [ring_z((0, cy, z), rx, ry, n, dz if i == len(rows)-1 else lambda y, i: 0, 2.2, lambda a, i: 1+.03*(i % 2)) for i, (z, rx, ry, cy) in enumerate(rows)]
        lip = [(x*.95, y*.95, z+.004) for x, y, z in R[-1]]
        sweep(b, R[::-1], mat, weight=skirt_w); sweep(b, [lip, R[-1]], LINING, weight=skirt_w)
    layer([(1.04, .145, .112, 0), (.96, .156, .124, 0), (.88, .176, .138, 0), (.80, .190, .151, 0), (.725, .202, .162, 0)], 24, lambda y, i: (0, -.022, .006, -.03, -.008)[i % 5], TUNIC)
    layer([(1.045, .150, .117, 0), (.96, .174, .141, 0), (.88, .197, .159, 0), (.84, .206, .167, 0)], 24, lambda y, i: -.045*(i % 2), JERKIN)

def arms(b):
    with b.mirrored():
        b.limb(["LeftArm", "LeftForeArm", "LeftHand"], [.058, .052, .037], n=9, mat=TUNIC, start=-.05, bones=["LeftShoulder", "LeftArm", "LeftForeArm"], soft=.028)
        b.hand(mat=SKIN, r=.0185, n=5, palm=(.1, .04))
        w = b.at("LeftHand"); e = b.at("LeftForeArm")
        b.loft([((e.x+.02, e.y, e.z), .058, .058), ((e.x+.05, e.y, e.z), .064, .064), ((e.x+.075, e.y, e.z), .056, .056)], n=9, axis="x", mat=CUFF, bone="LeftForeArm")   # rolled sleeve
    # bow arm: hard bracer
    y, z = w.y, w.z; F = dict(bone="LeftForeArm")
    b.loft([((.535, y, z), .061, .060), ((.55, y, z), .058, .057), ((.68, y, z), .047, .046), ((.692, y, z), .053, .052)], n=10, axis="x", mat=JERKIN, **F)
    b.box((.14, .05, .02), (.61, y, z-.052), rot=(0, 5, 0), mat=STRAP, bevel=.005, **F)
    for x, r in ((.575, .058), (.612, .054), (.65, .051)): b.loft([((x-.009, y, z), r, r), ((x+.009, y, z), r, r)], n=10, axis="x", mat="gold" if x == .612 else STRAP, **F)
    # draw arm: cloth wraps and a two-finger tab
    F = dict(bone="RightForeArm")
    for i in range(5):
        x = -.535-.035*i; r = .053-.0028*i
        b.torus(r, .013, (x, y, z), rot=(0, 90+(9 if i % 2 else -9), 0), mat=RUST if i == 4 else CUFF, n=9, m=4, **F)

def legs(b):
    with b.mirrored():
        b.limb(["LeftUpLeg", "LeftLeg", "LeftFoot"], [.082, .064, .048], n=10, mat=TROUSER, start=-.03, bones=["Hips", "LeftUpLeg", "LeftLeg"], soft=.03, end=b.at("LeftFoot", dz=.12))
        x = b.at("LeftFoot").x; L = ["LeftLeg", "LeftFoot"]
        b.loft([((x, .022, .06), .056, .062), ((x, .02, .13), .053, .058), ((x, .012, .22), .060, .063), ((x, .008, .32), .070, .073), ((x, .004, .40), .074, .077)], n=12, mat=BOOT, bones=L, soft=.02)
        b.loft([((x, .006, .335), .080, .084), ((x, .006, .345), .090, .094), ((x, .002, .425), .096, .100), ((x, .002, .44), .088, .092), ((x, .002, .43), .066, .070)], n=12, mat=CUFF, caps=False, bone="LeftLeg")
        b.loft([((x, .006, .40), .066, .07), ((x, .006, .335), .080, .084)][::-1], n=12, mat=STRAP, caps=False, bone="LeftLeg")
        b.torus(.060, .011, (x, .02, .135), rot=(8, 0, 0), mat=STRAP, n=10, m=4, bones=L, soft=.02)
        b.box((.02, .014, .03), (x+.03, -.036, .137), mat="gold", bone="LeftFoot")
        foot = [(-.225, .028, .030, .020), (-.205, .034, .046, .029), (-.15, .040, .056, .036), (-.08, .050, .055, .046), (-.02, .064, .053, .060), (.05, .066, .050, .062), (.09, .056, .040, .050), (.10, .05, .02, .03)]
        F = ["LeftFoot", "LeftToeBase"]
        sweep(b, [[(x+.004, -.232, .028)]] + [ring_y((x+.004, y, cz), rx, rz, 10, power=2.6) for y, cz, rx, rz in foot] + [[(x+.004, .103, .05)]], BOOT, bones=F, soft=.02)
        sole = [(-.226, .034), (-.18, .056), (-.10, .062), (-.03, .054), (.05, .054), (.098, .036)]
        pts = [(x+.004+q, y) for y, q in sole] + [(x+.004-q, y) for y, q in sole[::-1]]; m = len(pts)
        b.mesh([(p, q, .0) for p, q in pts] + [(p, q, .022) for p, q in pts], [tuple(range(m))[::-1], tuple(range(m, 2*m))] + [(i, (i+1) % m, (i+1) % m+m, i+m) for i in range(m)], mat=STRAP, bones=F, soft=.02)

def gear(b):
    # quiver slung low across the back: the head tips far back in Death and Hurt and must miss the feathers
    lo, hi = Vector((.13, .232, 1.12)), Vector((-.20, .250, 1.36)); d = (hi-lo).normalized(); Q = dict(bone="Spine2")
    at = lambda t: lo + (hi-lo)*t
    b.tube([lo-d*.012, lo, at(.5), hi], [.036, .048, .054, .062], n=10, mat=JERKIN, **Q)
    for t, r, m in ((.06, .056, STRAP), (.52, .061, STRAP), (.95, .070, CUFF)): b.tube([at(t)-d*.018, at(t)+d*.018], r, n=10, mat=m, **Q)
    b.tube([hi-d*.004, hi+d*.003], .056, n=10, mat=LINING, **Q)
    u = d.cross(Vector((0, 1, 0))).normalized(); v = d.cross(u)
    for i, (p, q, h) in enumerate([(-.034, -.012, .14), (.0, -.034, .165), (.034, -.010, .13), (.02, .028, .175), (-.022, .026, .15)]):
        o = u*p + v*q; arrow(b, hi+o*1.45+d*h, hi+o-d*.05, "cloth_neutral" if i == 3 else RUST, r=.0065, head=False, **Q)
    # belt: pouch on the left, knife on the right
    P = dict(weight=lambda v: {"Hips": .65, "LeftUpLeg": .35})
    b.box((.062, .085, .085), (.186, -.050, .975), rot=(0, -8, -18), mat=CUFF, bevel=.012, **P); b.box((.07, .092, .036), (.185, -.050, 1.01), rot=(0, -8, -18), mat=STRAP, bevel=.008, **P)
    b.box((.012, .02, .02), (.222, -.062, .985), mat="gold", **P)
    K = dict(weight=lambda v: {"Hips": .55, "RightUpLeg": .45}); r = (-14, 9, 14)
    b.box((.026, .05, .19), (-.208, -.035, .92), rot=r, mat=STRAP, bevel=.007, taper=(1, 1.15), **K)
    b.box((.034, .075, .018), (-.196, -.010, 1.022), rot=r, mat="iron", bevel=.004, **K); b.box((.026, .034, .095), (-.189, .003, 1.075), rot=r, mat=CUFF, bevel=.007, **K)
    b.box((.034, .042, .02), (-.183, .016, 1.128), rot=r, mat="iron", bevel=.005, **K)

    # bow, measured from the original: x is toward the target, the string side faces the body
    B = dict(bone="Left_arch1"); y0 = .055
    grip = Vector((.802, y0, 1.408)); tilt = Euler((math.radians(-17), 0, math.radians(4))).to_matrix()      # canted in the fist so the upper limb misses the hood in Run
    def bp(y, x): return grip + tilt @ Vector((x-grip.x, y, y*.103 + (x-.80)*.17))
    key = [(0, .802, .018), (.07, .812, .018), (.16, .846, .023), (.28, .845, .022), (.41, .806, .019), (.53, .748, .016), (.61, .706, .014), (.655, .696, .013), (.695, .716, .010)]
    limb = lambda y: lerp_table(key, y)
    ys = [y for y in (0, .04, .075, .11, .16, .22, .28, .345, .41, .47, .53, .57, .61, .655, .695)]
    half = [(y, sum(limb(abs(y+e))[0] for e in (-.03, 0, .03))/3 if y < .65 else limb(y)[0], limb(y)[1]) for y in ys]
    path = [(-y, x, r) for y, x, r in half[:0:-1]] + half
    b.tube([bp(y, x) for y, x, _ in path], [r for *_, r in path], n=6, mat=BOW, **B)
    b.tube([bp(-.075, .816), bp(0, .805), bp(.075, .816)], .0225, n=7, mat=STRAP, **B)
    for s in (-1, 1):
        for y, x, r in ((.10, .822, .026), (.41, .805, .023), (.635, .702, .018)):
            b.tube([bp(s*(y-.014), x), bp(s*(y+.014), x)], r, n=6, mat=RUST if y == .41 else CUFF, **B)
    b.tube([bp(y, .684) for y in (-.64, -.32, 0, .32, .64)], .0042, n=4, mat=STRING, rnd=.5,
           weight=lambda v: {"Left_arch2": 1-min(1, abs(v.y-y0)/.61), "Left_arch1": min(1, abs(v.y-y0)/.61)})
    # The clips never move the rig's "arrow" bone (it stays on the floor), so the arrow is held by the drawing
    # hand; this direction meets the bow's grip from the nock to full draw.
    n = Vector((-.805, .045, 1.402)); arrow(b, n, n + Vector((-.985, .085, -.135)).normalized()*.66, RUST, r=.0068, bone="RightHand")

@character("HeroArcher", skel="Archer", clips="Archer", tris=9000)
def heroarcher(b):
    for part in (legs, skirt, torso, arms, mantle, hood, head, gear): part(b)
