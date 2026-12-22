"""Structure: modular pieces placed edge to edge.

Seams: anything that crosses x=+-0.5 (or a floor's border) is cut flush there, and both halves share
rnd, depth and pattern origin, whichever prop they belong to. Those values are constants, never b.rng."""
import math
from mathutils import Vector, noise
from kit import prop

# ---- shared stone work
PLINTH, FACE, JOINT, MORTAR = .1, .09, .076, .0775                  # half thickness: plinth and cap, courses, their back edge, mortar
ROWS = [(0, .2), (.2, .5), (.5, .8), (.8, 1.1), (1.1, 1.4), (1.4, 1.7), (1.7, 1.86)]   # odd rows are cut at the ends
SEAM_RND = [.45, .3, .6, .75, .4, .55, .35, .5]      # per row; the last is the cap
WALL = lambda u, v, w: (u, -w, v)
UP = lambda u, v, w: (u, v, w)
LEFT = lambda u, v, w: (-w, -u, v)
RIGHT = lambda u, v, w: (w, u, v)
BACK = lambda u, v, w: (-u, w, v)

def inset(pts, d):
    """Moves each edge i (pts[i] to pts[i+1], counter-clockwise) inward by d[i]."""
    out = []; n = len(pts)
    for i in range(n):
        p, a, c = Vector(pts[i]), Vector(pts[i-1]), Vector(pts[(i+1) % n])
        e, f = (p-a).normalized(), (c-p).normalized()
        m, k = Vector((-e.y, e.x)), Vector((-f.y, f.x)); det = m.x*k.y - m.y*k.x
        if abs(det) < .2: out.append(p + (m+k).normalized()*(d[i-1]+d[i])/2)
        else: out.append(p + Vector((d[i-1]*k.y - d[i]*m.y, d[i]*m.x - d[i-1]*k.x))/det)
    return out

def slab(b, pts, flags, top, base, bottom=None, to=WALL, two=False, ch=.016, mat="stone", rnd=None, org=None, rough=.004, split=.35):
    """Dressed stone or board: polygon in (u, v) raised along w from base to a chamfered face at top.
    One flag per edge: j mortar joint, g joint with its side visible, r exposed, c cut flush (continues
    in the neighbour; turns off all randomness). bottom: how far visible sides go down.
    two: mirrored face on the other side. org: pattern origin."""
    r = b.rng; fixed = "c" in flags
    if split and not fixed:
        q, fl = [], ""
        for i, p in enumerate(pts):
            c = pts[(i+1) % len(pts)]; q.append(p); fl += flags[i]; t = r.uniform(.35, .65)
            if math.dist(p, c) > split and flags[i] in "jg": q.append((p[0]+(c[0]-p[0])*t, p[1]+(c[1]-p[1])*t)); fl += flags[i]
        pts, flags = q, fl
    n = len(pts); rand = (lambda lo, hi: 1) if fixed else r.uniform
    outer = inset(pts, [.005 if f in "jg" else 0 for f in flags])
    def ring():
        inner = inset(outer, [0 if f == "c" else ch*rand(.75, 1.3) for f in flags])
        if not fixed and r.random() < .5:      # a knocked corner
            i = r.randrange(n); c = sum(inner, Vector((0, 0)))/n; inner[i] += (c-inner[i]).normalized()*r.uniform(.006, .016)
        return [(p.x, p.y, top + (0 if fixed else r.uniform(-rough, rough))) for p in inner]
    vs = [(p.x, p.y, base) for p in outer] + ring()
    fs = [list(range(n, 2*n))] + [[i, (i+1) % n, n+(i+1) % n, n+i] for i in range(n)]
    if two:
        vs += [(p.x, p.y, -base) for p in outer] + [(x, y, -w) for x, y, w in ring()]
        fs += [list(range(3*n, 4*n))[::-1]] + [[2*n+i, 3*n+i, 3*n+(i+1) % n, 2*n+(i+1) % n] for i in range(n)]
    elif bottom is not None: vs += [(p.x, p.y, bottom) for p in outer]
    if two or bottom is not None:
        fs += [[2*n+i, 2*n+(i+1) % n, (i+1) % n, i] for i in range(n) if flags[i] != "j"]
    idx = b.mesh([to(*v) for v in vs], fs, mat=mat, rnd=rnd)
    off = Vector((0, 0, 0)) if org is not None else Vector([r.uniform(0, 20) for _ in range(3)])
    o = org or (0, 0, 0)
    for i, (u, v, w) in zip(idx, vs): b.lp[i] = Vector((u-o[0], v-o[1], w)) + off
    return idx

def quad(x0, x1, z0, z1): return [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]

def seam(row, side):
    """rnd and pattern origin of the stone cut by the end at side (-1 or 1)."""
    return dict(rnd=SEAM_RND[row], org=(side*.5 - 3.1*row, 1.7*row))

def stone(b, row, x0, x1, z0=None, z1=None, flags=None, **k):
    """A wall stone, seen on both faces. Default flags follow from where it ends."""
    a, c = ROWS[row]; z0 = a if z0 is None else z0; z1 = c if z1 is None else z1
    end = "c" if row % 2 else "r"
    f = flags or "j" + (end if x1 > .499 else "j") + "j" + (end if x0 < -.499 else "j")
    if "c" in f: k = {**seam(row, 1 if x1 > .499 else -1), **k}
    d = PLINTH if row == 0 else FACE
    slab(b, quad(x0, x1, z0, z1), f, d - (.002 if row == 0 and "c" not in f else 0), JOINT, two=True, ch=.02 if row == 0 else .016, rough=.002 if row == 0 else .004, **k)

def course(b, row, z1=None, **k):
    j = lambda: b.rng.uniform(-.035, .035)
    if row % 2: xs = [-.5, -.25, .25, .5]
    else: xs = [-.5, j(), .5]
    for x0, x1 in zip(xs, xs[1:]): stone(b, row, x0, x1, z1=z1, **k)

def cap(b, z0, z1, end=False, y=PLINTH, mat="stone_light"):
    """Coping seen from above. Joints at +-0.25; cut at the ends, or finished at +X."""
    for i, (x0, x1) in enumerate([(-.5, -.25), (-.25, .25), (.25, .5)]):
        f = ["rgrc", "rgrg", "rrrg" if end else "rcrg"][i]
        k = seam(7, -1 if i == 0 else 1) if "c" in f else {}
        slab(b, quad(x0, x1, -y, y), f, z1, z1-.022, z0, to=UP, ch=.022, mat=mat, rough=.0015, **k)

def core(b, x0, x1, z1): b.box((x1-x0, 2*MORTAR, z1), ((x0+x1)/2, 0, z1/2), mat="mortar", skip="-z")

# ---- the door arch, shared by both doorways and both doors
ARCH_R = (.4**2 + .12**2) / .24; ARCH_Z = 1.5 - ARCH_R
def arch(x, drop=0): return ARCH_Z - drop + math.sqrt(ARCH_R**2 - x*x)
def arch_pts(x0, x1, n, drop=0): return [(x0+(x1-x0)*i/n, arch(x0+(x1-x0)*i/n, drop)) for i in range(n+1)]

def voussoirs(b, cz, R, half, n, bx, top, d=.097, key=None):
    """Fan of n stones around an arch centered on (0, cz), filling out to x=+-bx and z=top."""
    def ray(a):
        s, c = math.sin(a), math.cos(a); t = min(bx/abs(s) if abs(s) > 1e-6 else 99, (top-cz)/c if c > 1e-6 else 99)
        return (s*t, cz+c*t)
    corner = math.atan2(bx, top-cz)
    for i in range(n):
        a0, a1 = -half + 2*half*i/n, -half + 2*half*(i+1)/n; am = (a0+a1)/2
        inner = [(R*math.sin(a), cz+R*math.cos(a)) for a in (a0, am, a1)]
        p = inner + [ray(a1)]; f = "rrg"
        for s in (1, -1):
            if a0 < s*corner < a1: p.append((s*bx, top))
        p.append(ray(a0)); m = len(p)
        for q in range(3, m-1): f += "r" if bx > .499 and abs(p[q][0]) > .499 and abs(p[q+1][0]) > .499 else "j"
        slab(b, p, f + "g", d + (.003 if i == n//2 else 0), JOINT, two=True, split=0, rough=.002, mat="stone_light", rnd=b.rng.uniform(.1, .9))

@prop("Wall_Stone", sharp=28)
def wall_stone(b):
    core(b, -.499, .499, 1.976)
    for r in range(7): course(b, r)
    cap(b, 1.86, 2)

@prop("Wall_Stone_Short", sharp=28)
def wall_stone_short(b):
    core(b, -.499, .499, .726)
    for r in (0, 1): course(b, r)
    course(b, 2, .61); cap(b, .61, .75)

@prop("Wall_Stone_Corner", sharp=28)
def wall_stone_corner(b):
    z = [r[0] for r in ROWS] + [1.86]
    for i, (lo, hi) in enumerate(zip(z, z[1:])):
        s = .24 if i == 0 else (.232, .22)[i % 2]
        b.box((s, s, hi-lo), (0, 0, (lo+hi)/2), bevel=.014, mat="stone", rnd=b.rng.uniform(.15, .85))
    b.box((.24, .24, .16), (0, 0, 1.94), bevel=.018, mat="stone_light")

@prop("Wall_Stone_End", sharp=28)
def wall_stone_end(b):
    core(b, -.499, .48, 1.976)
    for r, (z0, z1) in enumerate(ROWS):
        q = .5 - (.2 if r % 2 else .32)
        if r % 2: stone(b, r, -.5, -.25); stone(b, r, -.25, q)
        else: stone(b, r, -.5, q)
        slab(b, quad(q, .5, z0, z1), "grgj", .1 if r == 0 else .097, JOINT, two=True, ch=.02, rough=.002, mat="stone_light", rnd=b.rng.uniform(.1, .9))
    cap(b, 1.86, 2, end=True)

@prop("Wall_Stone_Broken", sharp=28)
def wall_stone_broken(b):
    b.prism([(-.499, 0), (.499, 0), (.499, 1.07), (.27, 1.07), (.2, .86), (.02, 1.04), (-.05, 1.12), (-.27, 1.36), (-.29, 1.66), (-.499, 1.68)], 2*MORTAR, mat="mortar")
    for r in (0, 1, 2): course(b, r)
    def bit(row, pts, fl, **k): slab(b, pts, fl, FACE, JOINT, two=True, split=0, **k)
    stone(b, 3, -.5, -.25); stone(b, 3, .25, .5, flags="jcrr")
    bit(3, [(-.25, .8), (.25, .8), (.25, .9), (.13, .93), (.05, 1.06), (-.02, 1.1), (-.25, 1.1)], "jrrrrjj")
    bit(4, [(-.5, 1.1), (-.03, 1.1), (-.08, 1.24), (-.2, 1.29), (-.24, 1.4), (-.5, 1.4)], "jrrrjr")
    stone(b, 5, -.5, -.25, flags="jrrc")
    bit(6, [(-.5, 1.7), (-.3, 1.7), (-.35, 1.79), (-.5, 1.84)], "jrrr")
    r = b.rng
    for x, y, s in ((.3, -.18, .17), (.08, -.2, .13), (-.12, -.17, .1), (.41, -.23, .09), (.2, .18, .16), (-.05, .2, .12), (.38, .2, .1), (.17, -.255, .07)):
        idx = b.box((s*1.25, s, s*.75), (x, y, s*.33), (r.uniform(-14, 14), r.uniform(-14, 14), r.uniform(-50, 50)), bevel=.014 if s > .12 else 0, jitter=.01, mat="stone")
        b.warp(idx, lambda v: (v.x, v.y, max(v.z, 0)))
    b.box((.2, .13, .11), (.33, .02, 1.14), (6, -9, 12), jitter=.012, mat="stone")

@prop("Doorway_Stone", sharp=28)
def doorway_stone(b):
    b.prism([(-.499, 0), (-.42, 0), (-.42, 1.4)] + arch_pts(-.36, .36, 4, -.03) + [(.42, 1.4), (.42, 0), (.499, 0), (.499, 1.976), (-.499, 1.976)], 2*MORTAR, mat="mortar")
    skew = 1.38 + .1*(1.38-ARCH_Z)/.4
    for r in range(4):
        e = "c" if r % 2 else "r"
        stone(b, r, -.5, -.4, flags="grg"+e); stone(b, r, .4, .5, flags="g"+e+"gr")
    slab(b, [(-.5, 1.1), (-.4, 1.1), (-.4, 1.38), (-.5, skew)], "grgr", FACE, JOINT, two=True)
    slab(b, [(.4, 1.1), (.5, 1.1), (.5, skew), (.4, 1.38)], "grgr", FACE, JOINT, two=True)
    voussoirs(b, ARCH_Z, ARCH_R, math.asin(.4/ARCH_R), 7, .5, 1.7)
    course(b, 6); cap(b, 1.86, 2)

@prop("Window_Stone", sharp=28)
def window_stone(b):
    w, o, sp = .17, .34, 1.33
    for x0, x1, z0, z1 in ((-.499, .499, 0, .83), (-.499, -w-.02, .83, 1.976), (w+.02, .499, .83, 1.976), (-w-.02, w+.02, 1.53, 1.976)):
        b.box((x1-x0, 2*MORTAR, z1-z0), ((x0+x1)/2, 0, (z0+z1)/2), mat="mortar", skip="-z" if z0 == 0 else "")
    for r in (0, 1, 2, 6): course(b, r, split=0)
    for r in (3, 4, 5): stone(b, r, -.5, -o); stone(b, r, o, .5)
    for z0, z1 in ((.8, 1.1), (1.1, sp)):
        for s in (-1, 1):
            x = sorted((s*w, s*o)); slab(b, quad(*x, z0, z1), "grgj" if s < 0 else "gjgr", .097, JOINT, two=True, rough=.002, mat="stone_light")
    voussoirs(b, sp, w, math.pi/2, 5, o, 1.7)
    b.box((.46, .216, .07), (0, 0, .825), bevel=.012, mat="stone_light")
    cap(b, 1.86, 2)

@prop("Archway", sharp=28)
def archway(b):
    for s in (-1, 1):
        b.box((.17, .2, .2), (s*.415, 0, .1), bevel=.016, mat="stone")
        z = [.19, .5, .8, 1.1, 1.4]
        for i, (z0, z1) in enumerate(zip(z, z[1:])):
            t = .004*(i % 2); slab(b, quad(*sorted((s*(.35+t), s*(.48-t))), z0, z1), "rrrr", .085-t, .069-t, two=True, split=0)
        b.box((.17, .2, .1), (s*.415, 0, 1.44), bevel=.016, mat="stone_light")
    n, R, cz = 9, .34, 1.48
    for i in range(n):
        k = i == n//2; a0, a1 = [math.pi*(j/n - .5) for j in (i, i+1)]; O = .52 if k else .485
        d = .1 if k else .086 + .004*(i % 2)
        p = [(q*math.sin(a), cz+q*math.cos(a)) for q, a in ((R-.02*k, a0), (R-.02*k, a1), (O, a1), (O, a0))]
        if k: p[2], p[3] = (p[2][0], 2), (p[3][0], 2)
        slab(b, p, "rrrr", d, d-.016, two=True, split=0, rough=.002, mat="stone_light" if k else "stone", rnd=b.rng.uniform(.1, .9))

@prop("Pillar_Stone")
def pillar_stone(b):
    b.box((.5, .5, .2), (0, 0, .1), bevel=.02, mat="stone")
    b.box((.43, .43, .1), (0, 0, .24), bevel=.025, mat="stone_light")
    z = [.28, .62, .95, 1.27, 1.6]
    for i, (z0, z1) in enumerate(zip(z, z[1:])):
        c = b.rng.uniform(-.03, .03)
        for lo, hi in ((-.18, c), (c, .18)):
            s, l = (hi-lo, .36), ((lo+hi)/2, 0)
            if i % 2: s, l = s[::-1], l[::-1]
            b.box((*s, z1-z0), (*l, (z0+z1)/2), bevel=.012, mat="stone")
    b.box((.4, .4, .06), (0, 0, 1.62), bevel=.014, mat="stone_light")
    b.box((.36, .36, .19), (0, 0, 1.735), taper=(1.28, 1.28), mat="stone", skip="-z +z")
    b.box((.5, .5, .18), (0, 0, 1.91), bevel=.022, mat="stone_light")

@prop("Stairs_Stone")
def stairs_stone(b):
    for i in range(4):
        y, z = -.5+.25*i, .125*i; c = (.12, -.16, .05, -.1)[i]
        for x0, x1 in ((-.5, c), (c, .5)):
            b.box((x1-x0, .262, .125), ((x0+x1)/2, y+.131 - (.012 if i == 3 else 0), z+.0625), bevel=.014, mat="stone", rnd=b.rng.uniform(.45, .95))
        if i < 3: b.box((1, .75-.25*i, .125), (0, .125+.125*i, z+.0625), bevel=.012, mat="stone", rnd=b.rng.uniform(.05, .35))

# ---- floors
def bed(b, u0, u1, v0, v1, w, to=UP):
    """Mortar only where a joint shows it: a hidden slab would waste the atlas."""
    b.mesh([to(u, v, w) for u, v in quad(u0, u1, v0, v1)], [[0, 1, 2, 3]], mat="mortar", rnd=.5)

def flags(b, z0, z1):
    """Flagstones whose joints avoid the tile border: border stones are halves of one shared stone."""
    ys = [-.5, -.22, .27, .5]
    rows = [(1, [-.5, -.08, .4, .5]), (0, [-.5, -.3, .24, .5]), (1, [-.5, -.08, .4, .5])]
    top, m = z1-.013, .008
    for y in ys[1:3]: b.box((.998, 2*m, top-z0), (0, y, (z0+top)/2), mat="mortar", rnd=.5, skip="-z -y +y")
    for j, (_, xs) in enumerate(rows):
        y0, y1 = (-.499 if j == 0 else ys[j]+m), (.499 if j == 2 else ys[j+1]-m)
        for x in xs[1:3]: b.box((2*m, y1-y0, top-z0), (x, (y0+y1)/2, (z0+top)/2), mat="mortar", rnd=.5, skip="-z -x +x" + ("" if j == 0 else " -y") + ("" if j == 2 else " +y"))
    tone = {(0, 0): .3, (0, 1): .7, (1, 0): .5, (1, 1): .15}
    for j, (row, xs) in enumerate(rows):
        for i in range(3):
            x0, x1, y0, y1 = xs[i], xs[i+1], ys[j], ys[j+1]; col = i % 2
            f = ("c" if j == 0 else "j") + ("c" if i == 2 else "j") + ("c" if j == 2 else "j") + ("c" if i == 0 else "j")
            org = ((.5 if i == 2 else -.5 if i == 0 else 0) - 3*col, (.5 if j == 2 else -.5 if j == 0 else 0) - 5*row)
            slab(b, quad(x0, x1, y0, y1), f, z1 - .003*((row+col) % 2), z1-.014, z0, to=UP, ch=.014, rnd=tone[row, col], org=org, rough=.0015)

@prop("Floor_Stone", sharp=28)
def floor_stone(b):
    flags(b, 0, .1)

@prop("Floor_Wood")
def floor_wood(b):
    b.box((.999, .999, .06), (0, 0, .03), mat="wood_dark", skip="-z")
    cuts, tone = [.18, -.27, .33, -.08, -.38], [.35, .8, .15, .6, .4]
    for i in range(5):
        y0 = -.5+.2*i; j = cuts[i]; top = .1 - (.004 if i % 2 else 0)
        edge = lambda e: "r" if e else "g"
        for x0, x1, o in ((-.5, j, j-1), (j, .5, j)):
            f = edge(i == 0) + ("c" if x1 == .5 else "g") + edge(i == 4) + ("c" if x0 == -.5 else "g")
            slab(b, quad(x0, x1, y0, y0+.2), f, top, top-.014, 0, to=UP, ch=.012, mat="wood", rnd=tone[i], org=(o, y0-3*i))
        for x in (j-.035, j+.035):
            for y in (.055, .145): b.cyl(.014, .012, (x, y0+y, top), n=5, mat="iron", skip="-z")

@prop("Floor_Dirt", sharp=60)
def floor_dirt(b):
    def h(x, y):
        k = min(1, 5*(.5-abs(x)))*min(1, 5*(.5-abs(y)))
        return .038 + k*.022*(noise.noise((x*4+7, y*4, 3)) + .5*noise.noise((x*9, y*9, 8)))
    b.box((1, 1, .038), (0, 0, .019), mat="dirt", skip="+z -z", rnd=.5, lp_origin=(0, 0, 0))
    b.grid(1, 1, 14, 14, h, mat="dirt", rnd=.5, lp_origin=(0, 0, 0))
    r = b.rng
    for x, y, s in ((-.27, .19, .045), (.31, .05, .036), (-.03, -.3, .04)):
        b.rock((s*1.2, s, .026), (x, y, h(x, y)+.001), (0, 0, r.uniform(0, 360)), mat="cobble")

@prop("Floor_Cobble", sharp=75)
def floor_cobble(b):
    b.box((1, 1, .066), (0, 0, .033), mat="mortar", skip="-z +z", rnd=.5)
    r = b.rng; W, H = .2, 1/6; hx, hy = .07, .058      # half size of the hole hidden under each cobble
    for j in range(7): bed(b, -.5, .5, max(-.5, -.5+H*(j-.5)+hy), min(.5, -.5+H*(j+.5)-hy), .066)
    for j in range(6):
        cs = [-.5+W*(i+.5*(1-j % 2)) for i in range(5 + j % 2)]
        for x0, x1 in zip([-9]+cs, cs+[9]):
            x0, x1 = max(-.5, x0+hx), min(.5, x1-hx)
            if x1 > x0: bed(b, x0, x1, -.5+H*(j+.5)-hy, -.5+H*(j+.5)+hy, .066)
    def cobble(cx, cy, k0, k1, fixed=None, worn=False):
        """Domed octagon; k0..k1 picks its corners, so a half is a run of 5 ending on the cut.
        worn: flat top."""
        half = fixed is not None; ring = []
        for q, z in ((1, .06), (.68, .097 if worn else .092)):
            for k in range(k0, k1):
                a = math.pi/4*k; m = q*(1.2 if k % 2 else 1)*(1 if half else r.uniform(.93, 1.03))
                ring.append((cx+m*.098*math.cos(a), cy+m*.082*math.sin(a), z))
        n = k1-k0
        if not worn: ring.append((cx, cy, .1 if half else r.uniform(.094, .101)))
        fs = ([list(range(n, 2*n))] if worn else [[n+i, n+(i+1) % n, 2*n] for i in range(n - half)]) + [[i, (i+1) % n, n+(i+1) % n, n+i] for i in range(n - half)]
        if half: fs.append([n-1, 0, n, 2*n, 2*n-1])
        b.mesh(ring, fs, mat="cobble", rnd=fixed, lp_origin=(cx-2*cy, 0, 0) if half else None)
    for j in range(6):
        cy = -.5+H*(j+.5)
        if j % 2:
            for i in range(4): cobble(-.3+W*i, cy, 0, 8, worn=(i+j//2) % 2 == 0)
            t = (.2, .75, .5)[j//2]; cobble(-.5, cy, -2, 3, t); cobble(.5, cy, 2, 7, t)
        else:
            for i in range(5): cobble(-.4+W*i, cy, 0, 8, worn=(i+j//2) % 2 == 0)

@prop("Ledge_Stone", sharp=28)
def ledge_stone(b):
    e, m = .485, .01
    for k, to in enumerate((WALL, RIGHT, BACK, LEFT)):
        for r, (z0, z1) in enumerate(((0, .2), (.2, .405))):
            xs = [-e, -.25, .25, e] if r else [-e, b.rng.uniform(-.05, .05), e]
            bed(b, -e, e, z0-m if r else 0, z0+m, e, to)
            lo, hi = z0+m, z1-m if r == 0 else z1
            for x in xs: bed(b, max(x-m, -e), min(x+m, e), lo, hi, e, to)
            for x0, x1 in zip(xs, xs[1:]): slab(b, quad(x0, x1, z0, z1), "jjjj", .498, .4845, to=to, rough=.002)
    flags(b, .4, .5)

@prop("Railing_Stone")
def railing_stone(b):
    cap(b, 0, .11, mat="stone"); cap(b, .49, .6)
    b.box((.998, .15, .115), (0, 0, .5185), mat="mortar")
    b.box((.998, .15, .085), (0, 0, .0425), mat="mortar", skip="-z")
    for x in (-.375, -.125, .125, .375):
        b.lathe([(.062, .1), (.062, .14), (.036, .165), (.068, .26), (.036, .4), (.058, .43), (.058, .47)], (x, 0, 0), mat="stone", n=8)

# ---- timber
def beam(b, L, w, h, loc, rot=(0, 0, 0), ch=.012, half=0, mat="wood_dark", rnd=None, org=None):
    """Bar along local X, w along Y, h along Z, long edges chamfered, ends flat.
    half=+-1: that Z side is a flush cut. org: pattern origin along local X (for bars cut at a seam)."""
    y, z = w/2, h/2; c = ch
    p = [(-y+c, -z), (y-c, -z), (y, -z+c), (y, z-c), (y-c, z), (-y+c, z), (-y, z-c), (-y, -z+c)]
    if half < 0: p = [(-y, -z), (y, -z)] + p[3:7]
    if half > 0: p = p[:3] + [(y, z), (-y, z)] + p[7:]
    n = len(p); vs = [(x, *q) for x in (-L/2, L/2) for q in p]
    fs = [list(range(n))[::-1], list(range(n, 2*n))] + [[i, (i+1) % n, n+(i+1) % n, n+i] for i in range(n)]
    idx = b.mesh(vs, fs, loc, rot, mat=mat, rnd=rnd)
    if org is not None:
        for i, v in zip(idx, vs): b.lp[i] = Vector((v[0]-org[0], v[1]-org[1], v[2]-org[2]))
    return idx

def plate(b, z, h, joint, rnd, w=.2):
    """Full-length beam butt-jointed inside the segment, so it runs unbroken across the ends."""
    for x0, x1, o in ((-.5, joint, joint-1), (joint, .5, joint)):
        c = (x0+x1)/2; beam(b, x1-x0, w, h, (c, 0, z), rnd=rnd, org=(o-c-9*rnd, 0, 0))

def half_posts(b, z0, z1, w=.07, y=.188):
    for s in (-1, 1):     # rot -90 about Y: local X up, local Z toward -X
        beam(b, z1-z0, y, w, (s*(.5-w/2), 0, (z0+z1)/2), (0, -90, 0), half=-s, rnd=.45, org=(-(z0+z1)/2, 4, s*(.5-w/2)-.5*s))

def stud(b, x, z0, z1, w=.09, y=.176, **k): beam(b, z1-z0, y, w, (x, 0, (z0+z1)/2), (0, -90, 0), **k)
def rail(b, x0, x1, z, h=.1, y=.176, **k): beam(b, x1-x0, y, h, ((x0+x1)/2, 0, z), **k)
def brace(b, x0, z0, x1, z1, w=.08, y=.164):
    beam(b, math.hypot(x1-x0, z1-z0), y, w, ((x0+x1)/2, 0, (z0+z1)/2), (0, -math.degrees(math.atan2(z1-z0, x1-x0)), 0))
def plaster(b, x0, x1, z0, z1): b.box((x1-x0, .132, z1-z0), ((x0+x1)/2, 0, (z0+z1)/2), mat="plaster", rnd=.5, lp_origin=(-3, 0, 0))
def pegs(b, pts, y):
    for x, z in pts:
        for s in (-1, 1): b.cyl(.016, .02, (x, s*y, z), (90, 0, 0), n=6, mat="wood_light", skip="+z" if s > 0 else "-z")

@prop("Wall_Timber")
def wall_timber(b):
    plaster(b, -.45, .45, .1, 1.9)
    plate(b, .07, .14, .13, .3); plate(b, 1.93, .14, -.2, .5); half_posts(b, .135, 1.865)
    rail(b, -.44, .44, 1.0, .11); stud(b, 0, .13, .955); stud(b, 0, 1.045, 1.87)
    brace(b, -.42, .2, -.03, .9); brace(b, .42, .2, .03, .9)
    pegs(b, [(-.465, 1), (.465, 1)], .094); pegs(b, [(0, 1)], .088)

@prop("Wall_Timber_Short")
def wall_timber_short(b):
    plaster(b, -.45, .45, .1, .65)
    plate(b, .07, .14, .13, .3); plate(b, .68, .14, -.2, .5); half_posts(b, .135, .615)
    stud(b, 0, .13, .62); brace(b, -.42, .17, -.03, .58); brace(b, .42, .17, .03, .58)
    pegs(b, [(-.465, .55), (.465, .55), (0, .37)], .092)

@prop("Doorway_Timber")
def doorway_timber(b):
    half_posts(b, 0, 1.52, w=.1)
    plate(b, 1.93, .14, -.2, .5)
    beam(b, 1, .2, .17, (0, 0, 1.585), rnd=.7)
    half_posts(b, 1.665, 1.865)
    plaster(b, -.45, .45, 1.64, 1.9)
    for x in (-.16, .16): stud(b, x, 1.66, 1.87, .08)
    for s in (-1, 1):
        b.prism([(s*.41, 1.36), (s*.41, 1.52), (0, 1.52), (0, 1.5)] + [(s*x, z) for x, z in arch_pts(.1, .4, 5)], .058, (0, .062, 0), mat="wood")
    pegs(b, [(s*.45, z) for s in (-1, 1) for z in (1.55, 1.63)], .096)

@prop("Window_Timber")
def window_timber(b):
    lo, hi, w = .86, 1.46, .19
    for r in ((-.45, .45, .1, lo-.05), (-.45, .45, hi+.05, 1.9), (-.45, -w-.03, lo-.05, hi+.05), (w+.03, .45, lo-.05, hi+.05)): plaster(b, *r)
    plate(b, .07, .14, .13, .3); plate(b, 1.93, .14, -.2, .5); half_posts(b, .135, 1.865)
    rail(b, -.44, .44, lo-.05); rail(b, -.44, .44, hi+.05)
    for s in (-1, 1): stud(b, s*(w+.03), lo-.01, hi+.01, .06, .17)
    b.box((.5, .22, .05), (0, 0, lo-.005), bevel=.01, mat="wood")
    stud(b, 0, lo, hi, .035, .05, ch=.006); rail(b, -w, w, 1.18, .035, .045, ch=.006)
    brace(b, -.42, .19, -.03, .76); brace(b, .42, .19, .03, .76)
    for s in (-1, 1):
        for i in range(2):
            b.box((.102, .03, .56), (s*(.248+.104*i), -.088, 1.175), mat="wood", bevel=.007, skip="+y")
        for z in (1.0, 1.35): b.box((.2, .022, .05), (s*.3, -.099, z), mat="iron", skip="+y")

@prop("Fence_Wood")
def fence_wood(b):
    for s in (-1, 1):
        x = sorted((s*.5, s*.44)); f = "rcrr" if s > 0 else "rrrc"
        slab(b, quad(*x, -.065, .065), f, .6, .565, 0, to=UP, ch=.03, mat="wood_dark", rnd=.45, org=(s*.5, 0))
    for z, t, y in ((.2, 1.2, -.012), (.43, -1.5, .01)):
        beam(b, .93, .05, .095, (0, y, z), (0, t, 0), mat="wood")
    beam(b, .5, .045, .1, (.02, -.052, .27), (0, -88, 0), mat="wood")
    for z in (.2, .43): b.cyl(.016, .02, (.02, -.078, z), (90, 0, 0), n=6, mat="iron", skip="-z")
    pegs(b, [(s*.465, z) for s in (-1, 1) for z in (.2, .43)], .066)

# ---- doors: hinge at the origin; arch coordinates are x - .39
W = .78
def door_top(x0, x1, n=2): return [(x+.39, z) for x, z in arch_pts(x0-.39, x1-.39, n, .02)]
def ring_handle(b, x, z):
    for s in (-1, 1):
        b.torus(.055, .013, (x, s*.047, z-.05), (90, 0, 0), n=8)
        b.box((.05, .03, .05), (x, s*.045, z), mat="iron", rnd=.8)

@prop("Door_Wood")
def door_wood(b):
    b.prism([(.01, .01), (W-.01, .01)] + [(x, z-.012) for x, z in door_top(.01, W-.01, 6)[::-1]], .036, mat="wood_dark")
    for i in range(5):
        x0, x1 = W*i/5, W*(i+1)/5; t = .002*(i % 2)
        slab(b, [(x0, 0), (x1, 0)] + door_top(x0, x1, 1)[::-1], "rrrr", .03-t, .018, two=True, split=0, ch=.01, rough=0, mat="wood", rnd=(.3, .7, .15, .85, .45)[i])
    for z in (.24, .98):
        b.box((.7, .084, .085), (.354, 0, z), bevel=.008, mat="iron")
        b.cyl(.024, .14, (.026, -.036, z), n=8, mat="iron", rnd=.2)
        for x in (.18, .39, .6):
            for s in (-1, 1): b.cyl(.02, .014, (x, s*.047, z), (-s*90, 0, 0), r2=.01, n=6, mat="iron", rnd=.9, skip="-z")
    b.box((.12, .072, .16), (.66, 0, .65), bevel=.008, mat="iron", rnd=.3)
    ring_handle(b, .66, .68)

@prop("Door_Iron")
def door_iron(b):
    out = [(0, 0), (W, 0)] + door_top(0, W, 6)[::-1]; n = len(out)
    inn = [tuple(p) for p in inset(out, [.055]*n)]
    vs = [(x, y, z) for y, r in ((-.028, out), (-.028, inn), (.028, out), (.028, inn)) for x, z in r]
    fs = []
    for i in range(n):
        j = (i+1) % n
        fs += [[i, j, n+j, n+i], [2*n+j, 2*n+i, 3*n+i, 3*n+j], [i, 2*n+i, 2*n+j, j], [n+i, n+j, 3*n+j, 3*n+i]]
    b.mesh(vs, fs, mat="iron", rnd=.35)
    for i in range(4):
        x = W*(i+1)/5; z1 = door_top(x, W)[0][1]-.03
        b.cyl(.023, z1-.03, (x, 0, (z1+.03)/2), (0, 0, 22.5), n=8, mat="iron", rnd=.6, skip="-z +z")
    for z in (.42, .98):
        b.box((W-.08, .066, .055), (W/2, 0, z), bevel=.008, mat="iron", rnd=.3)
        for i in range(4):
            for s in (-1, 1): b.cyl(.022, .014, (W*(i+1)/5, s*.038, z), (-s*90, 0, 0), r2=.012, n=6, mat="iron", rnd=.9, skip="-z")
    for z in (.24, 1.16): b.cyl(.034, .13, (.034, 0, z), n=8, mat="iron", rnd=.15)
    b.box((.15, .076, .19), (.66, 0, .7), bevel=.01, mat="iron", rnd=.2)
    ring_handle(b, .66, .73)
