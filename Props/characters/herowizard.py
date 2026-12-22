"""An old battle-mage: bent pointed hat, long beard, bell sleeves and a flared knee-length robe over tall boots."""
from rig import *

ROBE = material("wiz_robe", "cloth_blue", "37385A", "4E5078")
MANTLE = material("wiz_mantle", "cloth_blue", "4C2F48", "67435F")
LINING = material("wiz_lining", "cloth_blue", "2A2438", "372F48")
TRIM = material("wiz_trim", "cloth_neutral", "A67A34", "CDA052")
SKIN = material("wiz_skin", "wax", "B58066", "D6A488")
HAIR = material("wiz_hair", "cloth_neutral", "BAB8AE", "E8E6DC")
SHADE = material("wiz_hair_shade", "cloth_neutral", "8B8A84", "B4B2AA")
BOOT = material("wiz_boot", "leather", "4C3222", "6E4A30")
CUFF = material("wiz_cuff", "leather", "6E4A2E", "966A42")
DARK = material("wiz_dark", "leather", "1C181C", "2C262C")
POTION = material("wiz_potion", "ceramic", "4E7A44", "78A860")

TAU = 2*math.pi
FRONT = -math.pi/2

def ramp(lo, hi, x):
    t = max(0., min(1., (x-lo)/(hi-lo))); return t*t*(3-2*t)

def lerp_table(rows, z):
    """rows: [(z, a, b, ...)], z rising."""
    if z <= rows[0][0]: return rows[0][1:]
    for p, q in zip(rows, rows[1:]):
        if z <= q[0]: t = (z-p[0])/(q[0]-p[0]); return tuple(x+(y-x)*t for x, y in zip(p[1:], q[1:]))
    return rows[-1][1:]

def skin(b, rows, mats, closed=True, **k):
    """Joins rows of points, listed like loft (rising along the outside). mats: one material, or one per band."""
    n = len(rows[0]); f0 = len(b.faces); mats = [mats]*(len(rows)-1) if isinstance(mats, str) else mats; m = n if closed else n-1
    idx = b.mesh([p for r in rows for p in r], [(j*n+i, j*n+(i+1) % n, (j+1)*n+(i+1) % n, (j+1)*n+i) for j in range(len(rows)-1) for i in range(m)], mat=mats[0], **k)
    for j, x in enumerate(mats):
        for i in range(m): b.mats[f0+j*m+i] = x
    return idx

# ---- robe skirt: a surface over (angle, height), ending at the knee so nothing has to follow a bending shin
SKIRT = [(.55, -.02, .43, .36), (.72, -.035, .372, .312), (.86, -.045, .328, .272), (.98, -.052, .29, .237), (1.16, -.062, .243, .195), (1.29, -.06, .2, .165)]
CUT = dict(front=.63, back=.76, flat=.03, split=.16, lift=.5)

def on_skirt(a, z, off=0.):
    cy, rx, ry = lerp_table(SKIRT, z); drop = ramp(1.2, .6, z)
    k = 1 + (.012 + .04*drop)*math.cos(9*(a-FRONT) + .5*math.sin(a)); u, v = math.cos(a), math.sin(a)
    s = (abs(u)**2.2 + abs(v)**2.2)**(-1/2.2)
    return Vector((u*s*(rx*k+off), cy + v*s*(ry*k+off), z))

def skirt_weight(v):
    """Hips into the thighs. The middle is an even blend, so the front panel keeps its width and lies on the cloth."""
    C = CUT; hip = ramp(.95, 1.27, v.z); x = .5*ramp(C["flat"], C["split"], abs(v.x)); left = .5 + (x if v.x > 0 else -x)
    shin = C["lift"]*ramp(.84, .62, v.z)*ramp(-.05, .2, v.y); w = {"Hips": hip}
    for s, k in (("Left", left), ("Right", 1-left)): w[s+"UpLeg"] = (1-hip)*k*(1-shin); w[s+"Leg"] = (1-hip)*k*shin
    return w

def skirt(b):
    n = 44; A = [TAU*i/n for i in range(n)]; hem = lambda a: CUT["front"] + (CUT["back"]-CUT["front"])*ramp(-.5, .8, math.sin(a))
    row = lambda up, off=0.: [on_skirt(a, hem(a)+up, off) for a in A]                                   # follows the hem
    body = lambda f: [on_skirt(a, hem(a)+.085 + (1.29-hem(a)-.085)*f, 0) for a in A]
    skin(b, [row(.06, -.014), row(0, -.012), row(0), row(.055)] + [body(f) for f in (0, .15, .3, .45, .6, .75, .88, 1)], [TRIM]*3 + [ROBE]*8, weight=skirt_weight, rnd=.5)
    skin(b, [row(.072, .001), row(.075, .007), row(.088, .007), row(.091, .001)], TRIM, weight=skirt_weight, rnd=.8)
    strip(b)

def strip(b):
    """The front panel: a closed slab lying on the robe, with the robe's own weights, eased so it keeps its width."""
    w = lambda v: skirt_weight(Vector((v.x*.5, v.y, v.z)))
    low = CUT["front"]+.13; zs = [low + (1.21-low)*f for f in (0, .1, .25, .4, .55, .7, .85, 1)]; half = lambda z: .088 - .02*(z-low)/.5
    def at(x, z, off):
        cy, rx, _ = lerp_table(SKIRT, z); return on_skirt(FRONT + x/rx, z, off)
    tip = .05; dip = lambda x, z: z - tip*(1-abs(x)/half(z)) if z == zs[0] else z; d = .024
    skin(b, [[at(u*(half(z)-.004), dip(u*half(z), z), .013) for u in (-1, -.5, 0, .5, 1)] for z in zs], MANTLE, closed=False, weight=w, rnd=.6)
    path = [(-half(z), z) for z in zs[::-1]] + [(0, low-tip)] + [(half(z), z) for z in zs]
    inner = [(x+(d if x < 0 else -d if x > 0 else 0), z+(d*1.2 if z <= low else 0)) for x, z in path]
    skin(b, [[at(x, z, -.012) for x, z in path], [at(x, z, .018) for x, z in path], [at(x, z, .018) for x, z in inner], [at(x, z, .01) for x, z in inner]], TRIM, closed=False, weight=w, rnd=.4)
    for i in range(3):
        z = low + .07 + .12*i; r = .036 - .003*i; b.prism([(0, -r*1.3), (r*.7, 0), (0, r*1.3), (-r*.7, 0)], .014, at(0, z, .014), mat="rune", rnd=.7, skip="+y", weight=w)

# ---- body
TORSO = [(1.16, -.055, .215, .175), (1.26, -.055, .195, .16), (1.36, -.05, .2, .16), (1.5, -.035, .222, .165), (1.62, -.02, .24, .16), (1.71, -.015, .235, .14), (1.78, -.025, .16, .105), (1.84, -.06, .085, .08)]
def on_torso(a, z, off=0.):
    cy, rx, ry = lerp_table(TORSO, z); u, v = math.cos(a), math.sin(a); s = (abs(u)**2.4+abs(v)**2.4)**(-1/2.4)
    return Vector((u*s*(rx+off), cy+v*s*(ry+off), z))

def torso_weight(v):
    z = v.z; k = [1., ramp(1.24, 1.32, z), ramp(1.33, 1.44, z), ramp(1.5, 1.66, z), 0]
    w = {n: k[i]-k[i+1] for i, n in enumerate(("Hips", "Spine", "Spine1", "Spine2"))}
    g = ramp(1.56, 1.68, z); w = {n: x*(1-g) for n, x in w.items()}
    for n, x in arm_weight(v.x).items(): w[n] = w.get(n, 0) + x*g
    return w

def body(b):
    b.loft([((0, c, z), rx, ry) for z, c, rx, ry in TORSO], n=20, power=2.4, mat=ROBE, weight=torso_weight, rnd=.5)
    zs = (1.27, 1.36, 1.46, 1.56, 1.66, 1.72)
    for s in (-1, 1):        # crossed robe fronts
        lane = [[on_torso(FRONT + s*(.1+.5*(z-1.27)) + d, z, o) for d, o in ((-.13, -.002), (-.1, .01), (.1, .01), (.13, -.002))] for z in zs]
        skin(b, lane, TRIM, closed=False, weight=torso_weight, rnd=.4)
    ps = [on_torso(math.radians(d), z, .012) for d, z in ((-150, 1.72), (-130, 1.62), (-105, 1.52), (-80, 1.43), (-52, 1.35), (-20, 1.28))]
    up = Vector((.45, 0, .9)).normalized()*.024
    skin(b, [[p-up*1.1-Vector((0, -.012, 0)) for p in ps], [p-up for p in ps], [p+up for p in ps], [p+up*1.1-Vector((0, -.012, 0)) for p in ps]], BOOT, closed=False, weight=torso_weight, rnd=.7)

def arm_weight(x):
    """Shared by the mantle and the sleeve under it, so they move as one. x: signed distance from the spine."""
    s, x = "Left" if x > 0 else "Right", abs(x); a = ramp(.15, .38, x); c = ramp(.06, .24, x)*(1-a)*.75
    return {s+"Arm": a, s+"Shoulder": c, "Spine2": 1-a-c}

def mantle(b):
    """Lies on top of the arms and hangs down in front and behind, so the sleeves come out under its edge."""
    n = 36; A = [TAU*i/n for i in range(n)]
    #     cy, rx, ry, height over the arm, height in front and behind
    T = [(0, -.012, .415, .255, 1.836, 1.5), (1, -.012, .4, .25, 1.843, 1.6), (2, -.015, .35, .23, 1.85, 1.73), (3, -.03, .24, .185, 1.858, 1.815), (4, -.05, .135, .13, 1.866, 1.85), (5, -.06, .118, .118, 1.892, 1.885)]
    def row(t, off=0.):
        cy, rx, ry, top, low = lerp_table(T, t); out = []
        for i, a in enumerate(A):
            u, v = math.cos(a), math.sin(a); m = ramp(.36, .95, abs(v)); e = ramp(1, 0, t)*(-1)**i
            out.append(Vector((u*(rx*(1+.02*e)+off), cy+v*(ry*(1+.03*e)+off), top+(low-top)*m + e*(.004+.016*m) + (off*.6 if off < 0 else 0)*(1-m))))
        return out
    def w(v):
        k = arm_weight(v.x); q = k.pop("Spine2"); neck = ramp(1.86, 1.89, v.z)*.6; lo = ramp(1.62, 1.5, v.z)*.4
        return {**k, "Neck": q*neck, "Spine2": q*(1-neck)*(1-lo), "Spine1": q*(1-neck)*lo}
    skin(b, [row(2, -.02), row(1, -.018), row(0, -.014), row(0, 0), row(.55, .004), row(1), row(2), row(3), row(4), row(5), row(5, -.025), row(4, -.03)],
         [MANTLE]*2 + [TRIM]*2 + [MANTLE]*4 + [TRIM, TRIM, LINING], weight=w, rnd=.35)
    b.lathe([(0, -.012), (.03, -.008), (.03, .006), (.018, .014), (0, .016)], (0, -.197, 1.79), (62, 0, 0), mat=TRIM, n=8, bone="Spine2")

def sleeves(b):
    S, E, H = b.at("LeftArm"), b.at("LeftForeArm"), b.at("LeftHand"); n = 14; y, z = S.y, S.z
    #     x, ry, rz, drop
    T = [(.18, .09, .085, .005), (.27, .092, .086, .005), (.38, .088, .088, .005), (.5, .085, .09, .008), (.57, .084, .092, .012), (.606, .086, .096, .016), (.65, .09, .102, .02),
         (.75, .104, .125, .036), (.86, .124, .155, .062), (.95, .142, .185, .092)]
    def ring(x, a, c, d, off=0.):
        out = []
        for i in range(n):
            t = TAU*(i+.5)/n; u, v = math.cos(t), math.sin(t); f = ramp(.6, .95, x)
            k = 1 + .05*f*math.cos(5*t)
            out.append(Vector((x+(.05*max(0, -v) - .03*max(0, v))*f, y+u*(a*k+off), z-d+v*(c*k+off))))
        return out
    def w(v):
        k = ramp(.52, .69, v.x); o = arm_weight(v.x); a = o["LeftArm"]; o["LeftArm"] = a*(1-k); o["LeftForeArm"] = a*k; return o
    rows = [ring(*t) for t in T]; end = T[-1]; lip = (.985, .15, .197, .1)
    inner = [ring(*lip, -.014), ring(.93, .138, .18, .088, -.018), ring(.8, .1, .12, .045, -.02), ring(.7, .05, .055, .01, -.01)]
    # rows run outward along +X, so angles turn the same way as loft's x axis
    skin(b, rows + [ring(*lip)] + inner, [ROBE]*9 + [TRIM]*2 + [LINING]*3, weight=w, rnd=.5)
    b.tube([(.66, y, z), (.85, y, z), (1.0, H.y, z), (1.03, H.y, z)], [.05, .045, .038, .036], n=8, mat=BOOT, bones=["LeftForeArm", "LeftHand"], soft=.01)
    b.tube([H+Vector((.02, -.015, -.012)), H.lerp(b.at('LeftHandThumb1'), .6), b.at('LeftHandThumb1', .012, -.006, -.006)], [.03, .031, .023], n=7, mat=SKIN, bone="LeftHand", rnd=.5)
    b.hand(SKIN, r=.0215, palm=(.125, .06), rnd=.5)

def legs(b):
    x = .13; K, F = b.at("LeftLeg"), b.at("LeftFoot"); shin = lambda z: K.y + (F.y-K.y)*min(1, (K.z-z)/(K.z-F.z))
    b.limb(["LeftUpLeg", "LeftLeg", "LeftFoot"], [.074, .066, .05], n=7, rings=2, start=.2, mat=ROBE, bones=["Hips", "LeftUpLeg", "LeftLeg"], soft=.02, rnd=.5)    # robe-colored: in a stride the thigh reads as a fold
    def foot(v):
        k = ramp(.14, .22, v.z); t = ramp(-.09, -.17, v.y); return {"LeftLeg": k, "LeftToeBase": (1-k)*t, "LeftFoot": (1-k)*(1-t)}
    ring = lambda z, r, dy=0.: ((x, shin(z)+dy, z), r*.94, r)
    b.loft([((x, .02, .1), .06, .082), ((x, .03, .17), .063, .076), ring(.235, .062), ring(.32, .068, .006), ring(.41, .079, .012), ring(.5, .08, .008), ring(.57, .077), ring(.585, .07)], n=10, mat=BOOT, weight=foot, rnd=.5)
    b.loft([ring(.505, .083, .006), ring(.5, .092, .004), ring(.54, .094), ring(.6, .1), ring(.612, .094), ring(.6, .074)], n=10, mat=CUFF, caps=False, bone="LeftLeg", rnd=.4)
    b.loft([ring(.497, .09, .004), ring(.497, .0965, .004), ring(.513, .0975, .003), ring(.514, .092, .003)], n=10, mat=TRIM, caps=False, bone="LeftLeg", rnd=.5)
    secs = [(.118, .042, .062, .045), (.085, .06, .066, .06), (.03, .066, .07, .075), (-.05, .068, .072, .078), (-.12, .075, .062, .056), (-.2, .073, .056, .044), (-.262, .052, .056, .034), (-.3, .016, .064, .014)]
    rows = [[Vector((x + rx*math.cos(TAU*(i+.5)/10), yy, max(.026, zc+rz*math.sin(TAU*(i+.5)/10)))) for i in range(10)] for yy, rx, zc, rz in secs]
    skin(b, rows, BOOT, weight=foot, rnd=.5); b.mesh(rows[0], [tuple(range(10))[::-1]], mat=BOOT, weight=foot, rnd=.5); b.mesh(rows[-1], [tuple(range(10))], mat=BOOT, weight=foot, rnd=.5)
    side = [(yy, rx+.006) for yy, rx, _, _ in secs]; edge = [(x+r, y) for y, r in side] + [(x-r, y) for y, r in side[::-1]]     # sole, thicker at the heel
    sole = lambda z: [Vector((p, q, z)) for p, q in edge[::-1]]; i = skin(b, [sole(.002), sole(.03)], DARK, weight=foot, rnd=.6); n = len(edge)
    b.mesh(sole(.002), [tuple(range(n))[::-1]], mat=DARK, weight=foot, rnd=.6)
    z, r, dy = .205, .074, .005      # ankle strap
    b.loft([ring(z-.013, r-.006, dy), ring(z-.011, r, dy), ring(z+.011, r+.001, dy), ring(z+.013, r-.005, dy)], n=10, mat=CUFF, caps=False, weight=foot, rnd=.8)
    b.box((.03, .014, .034), (x+.042, shin(z)+dy-r*.86, z), (0, 0, 28), mat=TRIM, weight=foot, rnd=.6)

# ---- head
def head(b):
    H = "Head"; X = lambda s, x, y, z: (s*x, y, z)
    parts = [((0, -.17, 1.99), (0, -.2, 1.985), .118, .112), ((0, -.23, 1.9), (0, -.2, 1.93), .075, .1), ((0, -.268, 1.862), (0, -.255, 1.88), .042, .06),
             ((0, -.316, 1.955), (0, -.372, 1.925), .02, .027), ((0, -.372, 1.925), (0, -.378, 1.894), .029, .018), ((0, -.1, 1.87), (0, -.13, 1.93), .068, .08)]
    for s in (-1, 1):
        parts += [(X(s, .018, -.308, 1.975), X(s, .088, -.262, 1.972), .026, .024), (X(s, .066, -.283, 1.898), X(s, .09, -.235, 1.915), .03, .026),
                  (X(s, .024, -.345, 1.905), X(s, .02, -.345, 1.905), .017, .017)]
    b.blob(parts, voxel=.0085, tris=800, smooth=3, mat=SKIN, rnd=.5, weight=lambda v: {"Head": ramp(1.83, 1.88, v.z), "Neck": 1-ramp(1.83, 1.88, v.z)})
    b.tube([b.at("Spine2", 0, 0, .03), b.at("Neck"), b.at("Head", 0, .01, .02)], [.075, .065, .062], n=10, mat=SKIN, bones=["Spine2", "Neck", H], rnd=.5)
    with b.mirrored():
        e = Vector((.045, -.296, 1.931)); b.rock((.036, .03, .03), e, mat="cloth_neutral", rough=0, rnd=1, bone=H)
        b.cyl(.0095, .01, e+Vector((.001, -.0145, .001)), (84, 0, 8), mat=DARK, n=6, bone=H)
        b.tube([(.125, -.17, 1.9), (.135, -.165, 1.945), (.148, -.145, 1.985)], [.014, .026, .008], n=6, mat=SKIN, bone=H, rnd=.6)
        for p, r in (([(.012, -.338, 1.968), (.05, -.336, 1.984), (.092, -.31, 1.987), (.14, -.275, 1.965)], [.014, .022, .02, 0]), ([(.03, -.34, 1.98), (.075, -.325, 2.0), (.125, -.295, 2.01)], [.012, .018, 0])):
            b.tube(p, r, n=5, mat=HAIR, bone=H, rnd=.9)     # brows
        for p, r in (([(.004, -.362, 1.885), (.04, -.348, 1.868), (.08, -.316, 1.82), (.1, -.298, 1.74), (.094, -.31, 1.69)], [.016, .028, .03, .02, 0]),):
            b.tube(p, r, n=6, mat=HAIR, weight=beard_weight, rnd=1)

def beard_weight(v):
    h, n = ramp(1.62, 1.86, v.z), ramp(1.48, 1.72, v.z); s = ramp(1.36, 1.56, v.z)
    return {"Head": h, "Neck": (1-h)*n, "Spine2": (1-h)*(1-n)*s, "Spine1": (1-h)*(1-n)*(1-s)}

def beard(b):
    def lock(p, r, mat, rnd, flat=.62, n=6):
        """Tapering strand, flattened front to back."""
        P = [Vector(q) for q in p]; i = b.tube(P, r, n=n, mat=mat, bone="Head", rnd=rnd)
        def squash(v):
            c = min((P[j].lerp(P[j+1], k/4) for j in range(len(P)-1) for k in range(5)), key=lambda q: abs(q.z-v.z)); return (v.x, c.y+(v.y-c.y)*flat, v.z)
        b.warp(i, squash); b.weigh(i, weight=beard_weight)
    lock([(0, -.255, 1.88), (0, -.285, 1.81), (0, -.3, 1.7), (.005, -.29, 1.58), (.015, -.275, 1.46), (.03, -.27, 1.36)], [.066, .108, .108, .086, .052, 0], HAIR, .6, n=10)
    for s in (-1, 1):
        lock([(s*.095, -.2, 1.93), (s*.098, -.235, 1.85), (s*.095, -.265, 1.75), (s*.08, -.275, 1.64), (s*.07, -.27, 1.54)], [.035, .06, .056, .038, 0], SHADE, .5)
        lock([(s*.045, -.3, 1.87), (s*.052, -.322, 1.78), (s*.045, -.34, 1.66), (s*.03, -.325, 1.55), (s*.035, -.315, 1.47)], [.03, .045, .042, .028, 0], HAIR, .85)
    lock([(0, -.325, 1.855), (.004, -.352, 1.78), (-.004, -.36, 1.67), (-.012, -.34, 1.54), (-.004, -.32, 1.42)], [.025, .036, .036, .027, 0], SHADE, .9)
    b.torus(.047, .013, (.004, -.31, 1.5), (0, 0, 0), mat=TRIM, n=8, weight=lambda v: beard_weight(Vector((0, 0, 1.5))))
    for x, y, zt, l, r in ((-.105, -.13, 1.95, .27, .036), (.105, -.13, 1.95, .29, .036), (-.075, -.065, 1.96, .31, .044), (.075, -.065, 1.96, .3, .044), (0, -.045, 1.96, .34, .048)):   # hair
        k = 1.12; b.tube([(x, y, zt), (x*k, y+.015, zt-l*.4), (x*k*1.1, y+.04, zt-l*.75), (x*k*1.2, y+.05, zt-l)], [r, r*1.1, r*.8, 0], n=6, mat=SHADE, rnd=b.rng.random(),
                          weight=lambda v: {"Head": ramp(1.72, 1.88, v.z), "Neck": (1-ramp(1.72, 1.88, v.z))*.6, "Spine2": (1-ramp(1.72, 1.88, v.z))*.4})

def hat(b):
    n = 22; O = Vector((0, -.165, 2.025)); tilt = Euler_x(-21)
    def ring(r, z, dx=0., dy=0., lean=0., squash=1., wave=0., drop=0.):
        out = []
        for i in range(n):
            a = TAU*i/n; u, v = math.cos(a), math.sin(a); f = ramp(-.25, .75, -v)*ramp(.16, .32, r) if wave else 0     # the front is short and turned up
            p = Vector((u*r*squash, v*r*(1.06-.24*f if wave else 1), .075*f + wave*math.sin(2*a+.5) + .5*wave*math.sin(3*a+1) - drop*abs(u)**3*(1-f))); q = Euler_x(-lean) @ p; out.append(O + tilt @ (q + Vector((dx, dy, z))))
        return out
    rows = [ring(.12, -.02), ring(.2, -.012, wave=.006, drop=.012), ring(.315, -.012, wave=.02, drop=.045), ring(.335, -.001, wave=.021, drop=.048), ring(.318, .008, wave=.02, drop=.045), ring(.23, .012, wave=.008, drop=.012), ring(.158, .02),
            ring(.152, .075), ring(.142, .13), ring(.136, .17, 0, .004), ring(.112, .215, .004, .012, 6), ring(.118, .235, .006, .016, 10), ring(.095, .3, .014, .045, 22), ring(.07, .355, .03, .095, 45), ring(.076, .37, .036, .115, 55), ring(.05, .385, .055, .185, 80), ring(.03, .365, .075, .245, 105), ring(.004, .325, .09, .29, 120)]
    skin(b, rows, [LINING]*2 + [TRIM]*2 + [MANTLE]*13, bone="Head", rnd=.75)
    # band and gem
    skin(b, [ring(.158, .018), ring(.166, .024), ring(.16, .072), ring(.148, .078)], TRIM, bone="Head", rnd=.3)
    g = O + tilt @ Vector((0, -.166, .05)); b.lathe([(.04, -.01), (.04, .006), (.03, .012)], g, (77, 0, 0), mat=BOOT, n=6, bone="Head"); b.rock((.05, .04, .062), g+Vector((0, -.012, .003)), mat="rune", rough=0, rnd=.8, bone="Head")

def Euler_x(d):
    from mathutils import Matrix
    return Matrix.Rotation(math.radians(d), 3, "X")

# ---- belt and gear
def gear(b):
    b.loft([((0, -.06, 1.185), .245, .205), ((0, -.06, 1.195), .252, .212), ((0, -.058, 1.255), .228, .19), ((0, -.058, 1.265), .215, .178)], n=20, power=2.2, mat=BOOT, bone="Hips", rnd=.7)
    b.box((.09, .025, .085), (0, -.268, 1.222), (-8, 0, 0), mat=TRIM, bevel=.008, bone="Hips", rnd=.6); b.box((.045, .02, .045), (0, -.278, 1.222), (-8, 0, 0), mat=DARK, bone="Hips")
    hang = skirt_weight
    def at(deg, z, off):
        return on_skirt(math.radians(deg), z, off)
    def rigid(c): return lambda v: hang(Vector((c.x, c.y, min(c.z, 1.1))))
    for deg, z, mat, r, h in ((-52, 1.09, "wiz_potion", .044, .1), (-24, 1.075, "cloth_red", .038, .12), (2, 1.1, "rune", .034, .09)):      # potions
        c = at(deg, z, r*.9); w = rigid(c)
        b.lathe([(0, -h/2), (r*.8, -h/2), (r, -h*.3), (r, h*.05), (r*.4, h*.35), (r*.4, h*.55)], c, mat=mat, n=8, weight=w, rnd=.6)
        b.cyl(r*.48, .026, c+Vector((0, 0, h*.62)), mat="wood_light", n=6, weight=w); b.torus(r*.95, .007, c+Vector((0, 0, -h*.1)), mat=BOOT, n=8, m=3, weight=w)
    c = at(208, 1.06, .035); w = rigid(c); yaw = 208+90      # spellbook
    k = len(b.verts)
    b.box((.13, .05, .165), c, (0, 0, yaw), mat="paper", weight=w)
    R = Matrix_z(yaw)
    for s in (-1, 1): b.box((.145, .012, .182), c + R @ Vector((0, s*.029, 0)), (0, 0, yaw), mat="cloth_red", weight=w, rnd=.3)
    b.box((.014, .07, .182), c + R @ Vector((-.07, 0, 0)), (0, 0, yaw), mat="cloth_red", weight=w, rnd=.3)
    b.box((.02, .078, .19), c + R @ Vector((.035, 0, .002)), (0, 0, yaw), mat=TRIM, weight=w)
    # scroll case across the lower back
    A, C = Vector((-.2, .185, 1.2)), Vector((.17, .175, 1.36)); d = (C-A).normalized(); q = lambda t: A.lerp(C, t); lw = {"Hips": .5, "Spine": .5}
    b.tube([A, C], .05, n=8, mat=BOOT, weight=lambda v: lw, rnd=.2)
    for t in (0, .25, .8, 1): b.tube([q(t)-d*.014, q(t)+d*.014], .057, n=8, mat=TRIM, weight=lambda v: lw, rnd=.5)
    b.tube([q(1.02), q(1.16)], [.034, .038], n=8, mat="paper", weight=lambda v: lw)

def Matrix_z(d):
    from mathutils import Matrix
    return Matrix.Rotation(math.radians(d), 3, "Z")

@character("HeroWizard", skel="Vampire", clips="Vampire", tris=9000)
def herowizard(b):
    skirt(b); body(b); mantle(b); beard(b); head(b); hat(b); gear(b)
    with b.mirrored(): sleeves(b); legs(b)
