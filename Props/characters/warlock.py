"""Warlock: a gaunt, pale man in a horned cowl. Raven-feather mantle, bone ribs over a split black coat, clawed hands burnt black by what he calls up."""
from rig import *
from mathutils import Euler
import herowizard as wiz
from herowizard import ramp, lerp_table, skin, skirt_weight, arm_weight, TAU, FRONT
from fleshgolem import Skin, flesh
from skeletonwarrior import BONE, OLD, VOID, EYE, RUST, CLOTH, sheet, ball, wrap

COAT = material("wlk_coat", "cloth_blue", "3E3944", "5A5360")
LINING = material("wlk_lining", "cloth_red", "4C181A", "6C2624")
HOOD = material("wlk_hood", "cloth_blue", "29262E", "403B46")
PLUME = material("wlk_plume", "cloth_blue", "20222C", "3D4152")
SHEEN = material("wlk_sheen", "cloth_blue", "3C4156", "666D86")
TROUSER = material("wlk_trouser", "cloth_neutral", "3A3334", "544A48")
PALE = material("wlk_pale", "wax", "A09A98", "CBC4BC")
PAINT = material("wlk_paint", "wax", "231C22", "352B32")
ASH = material("wlk_ash", "wax", "3A313C", "5A4C5C")          # the hands
HAIR = material("wlk_hair", "cloth_neutral", "17151A", "2C2930")
BOOT = material("wlk_boot", "leather", "2A2224", "44383A")
BELT = material("wlk_belt", "leather", "4A3024", "6C4833")
STEEL = material("wlk_steel", "iron", "4A4C54", "72757E")

def around(table, a, z, off=0., fold=0., power=2.3):
    """A point on an upright body of sections [(z, cy, rx, ry), ...]."""
    cy, rx, ry = lerp_table(table, z); u, v = math.cos(a), math.sin(a); s = (abs(u)**power + abs(v)**power)**(-1/power); k = 1+fold
    return Vector((u*s*(rx*k+off), cy + v*s*(ry*k+off), z))

# ---- coat
TORSO = [(1.14, -.055, .2, .162), (1.26, -.055, .172, .14), (1.36, -.05, .182, .145), (1.5, -.035, .212, .155), (1.62, -.02, .232, .155), (1.71, -.015, .23, .138), (1.78, -.025, .16, .105), (1.84, -.06, .085, .08)]
TAILS = [(.45, .01, .39, .36), (.6, -.01, .36, .325), (.72, -.025, .335, .292), (.86, -.04, .305, .256), (.98, -.048, .275, .225), (1.16, -.056, .222, .18), (1.29, -.056, .188, .152)]
on_torso = lambda a, z, off=0.: around(TORSO, a, z, off)

def body(b):
    b.loft([((0, c, z), rx, ry) for z, c, rx, ry in TORSO], n=18, power=2.3, mat=COAT, weight=wiz.torso_weight, rnd=.5)
    zs = (1.2, 1.34, 1.48, 1.62, 1.76)      # the coat hangs open over a red vest
    half = lambda z: .3 + .75*(z-1.2)
    skin(b, [[on_torso(FRONT+half(z)*u, z, .006) for u in (-1, -.5, 0, .5, 1)] for z in zs], CLOTH, closed=False, weight=wiz.torso_weight, rnd=.6)
    for s in (-1, 1):
        lane = [[on_torso(FRONT+s*half(z)+d, z, o) for d, o in ((-.09, .001), (-.07, .017), (.07, .017), (.09, .001))] for z in zs]
        skin(b, lane, HOOD, closed=False, weight=wiz.torso_weight, rnd=.7)
    # somebody's ribs, worn as a breastplate
    b.tube([on_torso(FRONT, z, o) for z, o in ((1.33, .02), (1.4, .028), (1.52, .03), (1.64, .028), (1.7, .02))], [.008, .02, .021, .024, .016], n=6, mat=BONE, weight=wiz.torso_weight, rnd=.7)
    for i, (z, reach) in enumerate(((1.655, 1.15), (1.585, 1.25), (1.515, 1.25), (1.445, 1.05), (1.385, .7))):
        for s in (-1, 1):
            r = .0165; n = 5 if i < 4 else 3
            b.tube([on_torso(FRONT+s*reach*t, z+.028*math.sin(t*2.2)-.03*t*t, .024) for t in [j/n for j in range(n+1)]], [r*1.1]+[r]*(n-1)+[r*.45], n=5, mat=BONE, weight=wiz.torso_weight, rnd=.35+.5*(i % 2))
    for z in (1.31, 1.375, 1.44, 1.505):        # and a spine down the back
        w = wiz.torso_weight(Vector((0, 0, z))); b.box((.058, .04, .044), on_torso(-FRONT, z, .008), (-8, 0, 0), mat=BONE, taper=(.7, .7), bevel=.009, weight=lambda v, w=w: w, rnd=.5)

def tails(b):
    n = 32; gap = .62; A = [FRONT+gap + (TAU-2*gap)*i/(n-1) for i in range(n)]
    tear = (.0, .075, .02, .12, .05, .01, .1, .035, .13, .02, .06)
    hem = lambda i: .6 + .13*ramp(.1, -.9, math.sin(A[i])) + tear[i*7 % 11] - (.05 if i in (15, 16) else 0)
    def row(f, off):
        out = []
        for i, a in enumerate(A):
            z = hem(i) + (1.25-hem(i))*f; out.append(around(TAILS, a, z, off, (.015+.045*ramp(1.15, .6, z))*math.cos(8*(a-FRONT)+.4)))
        return out
    F = (0, .16, .34, .54, .76, 1)
    skin(b, [row(f, -.013) for f in F[:0:-1]] + [row(0, -.007)] + [row(f, 0) for f in F], [LINING]*5 + [COAT]*6, closed=False, weight=skirt_weight, rnd=.5)
    # red cloth down the front, between the coat's edges
    w = lambda v: skirt_weight(Vector((v.x*.5, v.y, v.z)))
    front = lambda x, t: (x*(1+.12*t), -.262 - .045*t + .9*x*x + .012*t*math.sin(x*55), 0, -1)
    sheet(b, [-.09, -.05, -.01, .035, .09], [.7, .6, .66, .54, .68], front, 1.2, rows=5, weight=w)
    for z, r in ((1.0, .034), (.9, .028)):        # a slit pupil and a mark under it
        t = (1.2-z)/.66; q = Vector((0, front(0, t)[1]-.006, z)); b.prism([(0, -r*1.7), (r*.55, 0), (0, r*1.7), (-r*.55, 0)], .012, q, mat=EYE, rnd=.6, skip="+y", weight=w)
    q = Vector((0, front(0, .3)[1]-.004, 1.0)); b.tube([q+Vector((.075*math.cos(TAU*i/10), .9*(.075*math.cos(TAU*i/10))**2, .066*math.sin(TAU*i/10))) for i in range(10)], .007, n=4, closed=True, mat=BONE, weight=w)

# ---- mantle: feathers over the shoulders
#     cy, rx, ry, height over the arm, height in front and behind
CAPE = [(0, -.012, .43, .27, 1.825, 1.5), (1, -.012, .4, .25, 1.84, 1.6), (2, -.015, .35, .23, 1.85, 1.73), (3, -.03, .24, .185, 1.858, 1.815), (4, -.05, .135, .13, 1.866, 1.85), (5, -.06, .118, .118, 1.885, 1.88)]

def on_cape(t, a, off=0.):
    cy, rx, ry, top, low = lerp_table(CAPE, t); u, v = math.cos(a), math.sin(a); m = ramp(.36, .95, abs(v)); low += (top-low)*.5*ramp(.72, .97, -v)      # shorter in front, over the ribs
    return Vector((u*(rx+off*.6), cy+v*(ry+off), top+(low-top)*m + off*(1-m)))

def cape_weight(v):
    k = arm_weight(v.x); q = k.pop("Spine2"); neck = ramp(1.86, 1.89, v.z)*.6; lo = ramp(1.62, 1.5, v.z)*.4
    return {**k, "Neck": q*neck, "Spine2": q*(1-neck)*(1-lo), "Spine1": q*(1-neck)*lo}

def mantle(b):
    n = 26; A = [TAU*i/n for i in range(n)]
    skin(b, [[on_cape(t, a, o) for a in A] for t, o in ((1, -.016), (.6, -.012), (.6, 0), (1.3, 0), (2, 0), (3, 0), (4, 0), (5, 0))], PLUME, weight=cape_weight, rnd=.3)
    for t0, t1, m, half, lift, mat in ((1.5, -.55, 23, .115, .006, PLUME), (2.6, .65, 22, .115, .014, SHEEN), (3.6, 1.95, 17, .14, .022, PLUME)):
        for i in range(m):
            a = TAU*(i+.5*(mat == SHEEN))/m; j = b.rng.uniform(-.18, .18); end = t1+j; at = lambda k: t0+(end-t0)*k; ow = lambda k: .014*k*k
            def p(k, d, h): t = at(k); q = on_cape(max(t, 0), a+d*half, lift+h+ow(k)); return q if t >= 0 else q + (on_cape(0, a, lift+h)-on_cape(.5, a, lift+h))*(-t*2)
            V = [p(0, 0, 0), p(.4, -1, 0), p(.4, 0, .01), p(.4, 1, 0), p(.78, -.8, 0), p(.78, 0, .01), p(.78, .8, 0), p(1, .1, 0)]
            b.mesh(V, [(0, 2, 1), (0, 3, 2), (1, 2, 5, 4), (2, 3, 6, 5), (4, 5, 7), (5, 6, 7)], mat=mat, weight=cape_weight, rnd=b.rng.random())
    # a rolled collar the hood sinks into
    c = lambda a, z, r: Vector((math.cos(a)*r, -.07+math.sin(a)*r*1.02, z + .02*math.sin(a)))
    n = 12; skin(b, [[c(TAU*i/n, z, r) for i in range(n)] for z, r in ((1.835, .15), (1.86, .172), (1.89, .162), (1.9, .135), (1.88, .115))], HOOD, weight=lambda v: {"Neck": .6, "Spine2": .4}, rnd=.8)
    # left shoulder: a small horned skull. Right: spikes
    p = on_cape(2.6, .05, .05) + Vector((0, 0, .015)); w = cape_weight(p); k = dict(weight=lambda v: w, rnd=.6); s0 = len(b.verts)
    b.blob([((0, .02, .02), (0, .0, .02), .062, .06), ((0, -.04, -.012), (0, -.085, -.035), .04, .026), ((-.036, -.028, .012), (.036, -.028, .012), .024, .024)], voxel=.011, tris=110, smooth=3, mat=BONE, **k)
    for s in (-1, 1):
        ball(b, (s*.034, -.05, .01), .021, mat=VOID, **k); b.tube([(s*.04, .0, .055), (s*.075, .02, .085), (s*.085, .06, .1), (s*.07, .1, .095)], [.018, .015, .01, 0], n=5, mat=OLD, **k)
    M = Euler((math.radians(-8), 0, math.radians(38))).to_matrix(); b.warp(range(s0, len(b.verts)), lambda v: p + M @ v)
    for a, L in ((math.pi-.35, .1), (math.pi, .15), (math.pi+.38, .11)):
        q = on_cape(2.1, a, .01); w2 = cape_weight(q); b.tube([q-Vector((0, 0, .02)), q+Vector((-.02, 0, L*.5)), q+Vector((-.065, math.sin(a)*.03, L))], [.026, .019, 0], n=5, mat=BONE, weight=lambda v, w2=w2: w2, rnd=.6)


# ---- arms
def sleeves(b):
    S, H = b.at("LeftArm"), b.at("LeftHand"); n = 12; y, z = S.y, S.z
    def ring(x, a, c, d=0., off=0., torn=0.):
        return [Vector((x + torn*(.0, .09, .03, .12, .015, .07)[i % 6], y+math.cos(t)*(a+off), z-d+math.sin(t)*(c+off))) for i in range(n) for t in [TAU*(i+.5)/n]]
    def w(v):
        k = ramp(.52, .69, v.x); o = arm_weight(v.x); a = o["LeftArm"]; o["LeftArm"] = a*(1-k); o["LeftForeArm"] = a*k; return o
    T = [(.18, .088, .083), (.27, .09, .084), (.38, .084, .082), (.5, .073, .074), (.565, .069, .072), (.606, .07, .074), (.65, .072, .076), (.72, .082, .09, .008)]
    skin(b, [ring(*t) for t in T] + [ring(.76, .098, .112, .018, torn=1), ring(.755, .09, .104, .018, torn=1), ring(.7, .062, .066, .004)], [COAT]*8 + [LINING]*2, weight=w, rnd=.5)
    b.tube([(.66, y, z), (.76, y, z), (.88, y, z), (.985, H.y, z), (1.03, H.y, z)], [.05, .056, .05, .038, .037], n=8, mat=ASH, bones=["LeftForeArm", "LeftHand"], soft=.01, rnd=.5)
    b.tube([H+Vector((.02, -.015, -.012)), H.lerp(b.at('LeftHandThumb1'), .6), b.at('LeftHandThumb1', .012, -.006, -.006)], [.03, .031, .023], n=6, mat=ASH, bone="LeftHand", rnd=.5)
    b.hand(ASH, r=.021, palm=(.122, .058), rnd=.5)
    for f in ("Thumb", "Index", "Middle", "Ring", "Pinky"):
        p, q = b.at(f"LeftHand{f}3"), b.at(f"LeftHand{f}4"); d = (q-p).normalized()
        b.tube([q-d*.02, q+d*.012+Vector((0, 0, .002)), q+d*.062-Vector((0, 0, .02))], [.016, .0145, 0], n=5, mat=BONE, bone=f"LeftHand{f}3", rnd=.7)

def forearms(b):
    y, z = b.at("LeftForeArm").y, b.at("LeftForeArm").z
    # left: a steel cuff. right: rags. Both: marks that burn
    k = dict(bone="LeftForeArm"); b.loft([((x, y, z), r, r*1.05) for x, r in ((.885, .052), (.885, .064), (.9, .067), (.955, .06), (.97, .057), (.97, .045))], n=10, axis="x", caps=False, mat=STEEL, **k)
    for a in (40, 140): b.tube([(.925, y+math.cos(math.radians(a))*r, z+math.sin(math.radians(a))*r) for r in (.055, .115)], [.014, 0], n=4, mat=STEEL, **k)
    wrap(b, (-.89, y, z), (-1, 0, 0), "RightForeArm", .053, 3, [(-.93, y+.03, z-.045), (-.94, y+.04, z-.08), (-.93, y+.05, z-.12), (-.95, y+.055, z-.155)], width=.045)
    for s, side in ((1, "Left"), (-1, "Right")):        # on the back of the hand
        H = b.at(side+"Hand"); P = lambda x, d: (H.x+s*x, H.y+d, H.z+.0385-.25*max(0, x-.09)*.4)
        for path in ([P(.02, .0), P(.06, -.012), P(.1, .0), P(.15, -.022)], [P(.06, -.012), P(.09, -.038)], [P(.1, .0), P(.14, .03)]): b.tube(path, .0062, n=4, mat=EYE, bone=side+"Hand", rnd=.6)

# ---- legs: the wizard's boots in black, with greaves
def legs(b):
    f0 = len(b.faces); wiz.legs(b); swap_ = {wiz.ROBE: TROUSER, wiz.BOOT: BOOT, wiz.CUFF: BELT, wiz.TRIM: STEEL, wiz.DARK: HAIR}
    b.mats[f0:] = [swap_.get(m, m) for m in b.mats[f0:]]
    K, F = b.at("LeftLeg"), b.at("LeftFoot"); shin = lambda z: K.y+(F.y-K.y)*min(1, (K.z-z)/(K.z-F.z)); arc = [math.radians(d) for d in (-155, -122, -90, -58, -25)]
    R = [(.25, .078), (.27, .082), (.4, .094), (.52, .104), (.6, .112), (.665, .108)]
    pt = lambda z, r, a, i: Vector((.13+math.cos(a)*r, shin(z)+math.sin(a)*r*1.06-(.014 if i == 2 else 0), z+(.05 if i == 2 and z > .6 else 0)-(.03 if i == 2 and z < .26 else 0)))
    skin(b, [[pt(z, r, a, i) for i, a in enumerate(arc)] for z, r in R], STEEL, closed=False, bone="LeftLeg", rnd=.5)

# ---- head
def head(b):
    k = dict(bone="Head"); s0 = len(b.verts)
    parts = [((0, -.16, 1.995), (0, -.19, 1.99), .112, .108), ((0, -.235, 1.9), (0, -.2, 1.925), .06, .088), ((0, -.284, 1.852), (0, -.265, 1.87), .029, .044),
             ((0, -.3, 1.965), (0, -.336, 1.922), .015, .016), ((0, -.337, 1.92), (0, -.328, 1.907), .016, .014), ((0, -.1, 1.87), (0, -.13, 1.93), .066, .078)]
    for s in (-1, 1):
        parts += [((s*.016, -.3, 1.982), (s*.088, -.25, 1.996), .023, .02), ((s*.064, -.277, 1.917), (s*.1, -.205, 1.936), .02, .026), ((s*.075, -.18, 1.875), (s*.04, -.25, 1.853), .03, .03)]
    F, _ = flesh(b, parts, 540, PALE, [((0, -.3, 1.972), (0, .2, -1), PAINT), ((0, -.3, 1.916), (0, .1, -1), PALE)], voxel=.0085, smooth=3, weight=lambda v: {"Head": ramp(1.83, 1.88, v.z), "Neck": 1-ramp(1.83, 1.88, v.z)})
    S = Skin(b, F); hit = lambda x, z: S.ray((x, -.6, z), (0, 1, 0))[0]
    b.tube([b.at("Spine2", 0, 0, .03), b.at("Neck"), b.at("Head", 0, .01, .02)], [.07, .06, .056], n=6, mat=PALE, bones=["Spine2", "Neck", "Head"], rnd=.5)
    for s in (-1, 1):
        e = hit(s*.043, 1.942); ball(b, e+Vector((0, -.001, 0)), (.04, .022, .025), mat=EYE, rnd=.8, **k)
        b.tube([hit(s*x, z)+Vector((0, .003, 0)) for x, z in ((.01, 1.957), (.045, 1.968), (.088, 1.99))], [.012, .0145, .006], n=5, mat=HAIR, rnd=.6, **k)      # brow
        for x, z0, z1 in ((.048, 1.915, 1.868), (.03, 1.915, 1.89)): b.tube([hit(s*x, z0)+Vector((0, .001, 0)), hit(s*(x+.002), (z0+z1)/2)+Vector((0, .001, 0)), hit(s*x, z1)], [.0065, .0055, 0], n=4, mat=PAINT, rnd=.4, **k)     # paint running down
    b.tube([hit(x, z)+Vector((0, .001, 0)) for x, z in ((-.04, 1.876), (-.015, 1.882), (.012, 1.882), (.043, 1.888))], [.002, .006, .006, .002], n=4, mat=PAINT, rnd=.2, **k)
    c = hit(0, 1.85); b.tube([c+Vector((0, .012, .012)), c+Vector((0, -.008, -.018)), c+Vector((0, -.018, -.07)), c+Vector((0, -.008, -.13))], [.022, .026, .017, 0], n=6, mat=HAIR, rnd=.7, **k)
    for s in (-1, 1): b.tube([hit(s*.012, 1.892), hit(s*.04, 1.888), hit(s*.05, 1.862)+Vector((0, -.003, -.02))], [.006, .008, 0], n=4, mat=HAIR, rnd=.7, **k)
    for s in (-1, 1):       # lank hair out of the hood
        for x, y, l, r in ((.105, -.22, .3, .026), (.088, -.255, .2, .017)):
            b.tube([(s*x, y+.02, 2.02), (s*(x+.012), y-.022, 1.93), (s*(x+.01), y-.04, 1.93-l*.5), (s*(x-.012), y-.05, 1.93-l)], [r*.7, r, r*.8, 0], n=5, mat=HAIR, weight=wiz.beard_weight, rnd=.8)

def hood(b):
    n = 16; k = dict(rnd=.4, weight=lambda v: {"Head": ramp(1.82, 1.92, v.z), "Neck": 1-ramp(1.82, 1.92, v.z)})
    #     y at the middle, height of the middle, half width, half height, how far the top leans forward
    def ring(y, z, rx, rz, lean, off=0.):
        out = []
        for i in range(n):
            a = TAU*i/n; u, v = math.cos(a), math.sin(a); peak = .1*max(0, v)**6
            out.append(Vector((u*(rx+off)*(1-.12*max(0, v)), y-lean*v, z+v*(rz+off)*(1+peak))))
        return out
    R = [ring(-.2, 1.965, .118, .125, .04), ring(-.245, 1.965, .126, .148, .05), ring(-.252, 1.965, .142, .165, .05), ring(-.2, 1.965, .156, .172, .04), ring(-.12, 1.965, .16, .17, .015), ring(-.03, 1.96, .14, .145, -.01), ring(.04, 1.945, .095, .1, -.03), ring(.1, 1.915, .045, .05, -.02), ring(.15, 1.87, .004, .004, 0)]
    # rows run front to back
    skin(b, R[::-1], [HOOD]*6 + [LINING]*2, **k)

def crown(b):
    k = dict(bone="Head"); C = Vector((0, -.15, 2.05)); band = lambda a, r: Vector((math.cos(a)*r*.158, -.15+math.sin(a)*r*.15, 2.052 - .028*math.sin(a)))
    A = [math.radians(d) for d in range(-150, -29, 20)]
    b.tube([band(a, 1.02) for a in A], .013, n=4, mat=STEEL, **k)
    # bone plate over the brow
    b.prism([(-.062, .02), (-.03, .05), (0, .1), (.03, .05), (.062, .02), (.04, -.012), (.014, -.018), (0, -.05), (-.014, -.018), (-.04, -.012)], .022, (0, -.31, 2.07), (-14, 0, 0), mat=BONE, bevel=.005, rnd=.8, **k)
    b.prism([(0, -.024), (.011, 0), (0, .03), (-.011, 0)], .012, (0, -.323, 2.076), (-14, 0, 0), mat=EYE, rnd=.7, **k)
    # horns, one of them snapped off
    H = [(.1, -.215, 2.06), (.145, -.225, 2.105), (.195, -.2, 2.165), (.222, -.14, 2.235), (.212, -.065, 2.3), (.17, .0, 2.345), (.115, .035, 2.37)]
    for s in (1, -1):
        P = [Vector((s*x, y, z)) for x, y, z in H]; P = P if s > 0 else P[:4]; pts, rs = [], []; m = 3
        for i in range(len(P)-1):
            for j in range(m):
                t = (i+j/m)/(len(H)-1); r = .046*(1-t)**.75+.004
                q = [P[max(0, min(len(P)-1, i+d))] for d in (-1, 0, 1, 2)]; f = j/m
                pts.append(.5*((2*q[1]) + (q[2]-q[0])*f + (2*q[0]-5*q[1]+4*q[2]-q[3])*f*f + (3*q[1]-q[0]-3*q[2]+q[3])*f**3)); rs.append(r*(1.1 if (i*m+j) % 2 else .93))
        pts.append(P[-1]); rs.append(0 if s > 0 else .028)
        b.tube(pts, rs, n=6, mat=OLD, rnd=.35, **k)
        if s < 0:
            e, d = pts[-1], (pts[-1]-pts[-2]).normalized(); b.tube([e-d*.012, e+d*.006, e+d*.034], [.029, .02, 0], n=4, mat=BONE, rnd=.9, **k)
            b.tube([pts[4]-(pts[5]-pts[4]).normalized()*.012, pts[4]+(pts[5]-pts[4]).normalized()*.02], .049, n=7, mat=STEEL, **k)

# ---- belt and what hangs from it
def gear(b):
    b.loft([((0, -.056, z), rx, ry) for z, rx, ry in ((1.165, .222, .182), (1.172, .24, .2), (1.245, .212, .178), (1.252, .19, .155))], n=18, power=2.3, mat=BELT, caps=False, bone="Hips", rnd=.4)
    c = Vector((0, -.262, 1.205)); k = dict(bone="Hips", rnd=.7)       # skull buckle
    b.rock((.085, .05, .075), c+Vector((0, 0, .014)), mat=BONE, rough=.05, sub=2, **k); b.box((.05, .036, .04), c+Vector((0, -.006, -.032)), mat=BONE, taper=(1.2, 1), bevel=.006, **k)
    for s in (-1, 1): ball(b, c+Vector((s*.019, -.021, .008)), .0135, mat=VOID, **k)
    at = lambda deg, z, off: around(TAILS, math.radians(deg), z, off, .03)
    def rigid(c): w = skirt_weight(Vector((c.x, c.y, min(c.z, 1.1)))); return dict(weight=lambda v: w)
    string = lambda v: {"Hips": 1.} if v.z > 1.15 else skirt_weight(v)
    # a soul in a lantern
    c = at(8, .99, .075); k = rigid(c); b.lathe([(0, -.055), (.036, -.04), (.044, 0), (.03, .04), (0, .06)], c, mat=EYE, n=7, rnd=.6, **k)
    b.lathe([(0, -.085), (.056, -.078), (.056, -.06), (0, -.056)], c, mat=STEEL, n=6, **k); b.lathe([(0, .056), (.058, .06), (.05, .078), (.016, .1), (0, .104)], c, mat=STEEL, n=6, **k)
    for i in range(5): d = Vector((math.cos(TAU*i/5), math.sin(TAU*i/5), 0)); b.tube([c+d*.05-Vector((0, 0, .065)), c+d*.06, c+d*.05+Vector((0, 0, .065))], .006, n=3, mat=STEEL, **k)
    b.tube([at(8, 1.18, .005), c+Vector((0, 0, .1))], .009, n=4, mat=STEEL, weight=string)
    # grimoire
    c = at(190, 1.02, .045); k = rigid(c); yaw = 280; R = wiz.Matrix_z(yaw)
    b.box((.15, .055, .19), c, (0, 0, yaw), mat="paper", **k)
    for s in (-1, 1): b.box((.168, .014, .212), c+R @ Vector((0, s*.032, 0)), (0, 0, yaw), mat=LINING, rnd=.3, **k)
    b.box((.016, .078, .212), c+R @ Vector((-.08, 0, 0)), (0, 0, yaw), mat=LINING, rnd=.3, **k)
    b.box((.03, .088, .222), c+R @ Vector((.04, 0, 0)), (0, 0, yaw), mat=BELT, rnd=.6, **k)
    o = c+R @ Vector((-.018, -.04, 0)); o2 = c+R @ Vector((-.018, .04, 0)); o = max((o, o2), key=lambda q: abs(q.x)); b.rock((.02, .05, .06), o, mat=EYE, rough=0, rnd=.7, **k)
    # finger bones on strings
    for deg, z in ((-28, 1.03), (-17, .99), (232, 1.02), (243, .97)):
        c = at(deg, z, .02); k = rigid(c); b.tube([at(deg, 1.18, .005), c+Vector((0, 0, .04))], .006, n=3, mat=HAIR, weight=string)
        b.tube([c+Vector((0, 0, q)) for q in (.045, .03, 0, -.03, -.045)], [.008, .016, .009, .016, .007], n=5, mat=BONE, **k)

@character("Warlock", skel="Vampire", clips="Vampire", tris=9000)
def warlock(b):
    body(b); tails(b); mantle(b); head(b); hood(b); crown(b); gear(b); forearms(b)
    with b.mirrored(): sleeves(b); legs(b)
