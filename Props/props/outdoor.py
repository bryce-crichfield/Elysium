"""Outdoor and town props."""
import math
import bmesh
from mathutils import Vector
from kit import prop


# ---- helpers
def beam(b, p, q, w, h, roll=0, **k):
    """Box running from p to q, w wide and h tall."""
    d = Vector(q) - Vector(p); n = d.length
    rot = (roll, -math.degrees(math.asin(max(-1, min(1, d.z/n)))), math.degrees(math.atan2(d.y, d.x)))
    return b.box((n, w, h), (Vector(p)+Vector(q))/2, rot, **k)

def ground(b, idx):
    b.warp(idx, lambda v: (v.x, v.y, max(v.z, 0)))

def plant(b, idx, n):
    """Lays a tube's first ring flat on the ground."""
    ground(b, idx); b.warp(idx[:n], lambda v: (v.x, v.y, 0))

def fit(b, lo, hi):
    """Scales the whole prop so its bounds are exactly lo..hi."""
    a = [min(v[i] for v in b.verts) for i in range(3)]; c = [max(v[i] for v in b.verts) for i in range(3)]
    b.warp(range(len(b.verts)), lambda v: [lo[i] + (v[i]-a[i])/(c[i]-a[i])*(hi[i]-lo[i]) for i in range(3)])

def boulder(b, size, loc, points=18, bevel=.02, rot=(0, 0, 0), **k):
    """Chiseled stone: the beveled hull of points on an ellipsoid, flat-bottomed. loc = center of its base."""
    bm = bmesh.new(); g = math.pi*(3 - math.sqrt(5)); vs = []
    for i in range(points):
        z = 1 - 2*(i+.5)/points; r = math.sqrt(1 - z*z); a = i*g + b.rng.uniform(-.35, .35); s = b.rng.uniform(.88, 1.1)
        
        v = Vector((r*math.cos(a), r*math.sin(a), z))
        v = Vector([math.copysign(abs(x)**.72, x)*s for x in v]); v.z = max(v.z, -.35); vs.append(v)
    for ax in range(3):
        lo, hi = min(v[ax] for v in vs), max(v[ax] for v in vs)
        for v in vs: v[ax] = ((v[ax]-lo)/(hi-lo) - (0 if ax == 2 else .5))*size[ax]
    for v in vs: bm.verts.new(v)
    res = bmesh.ops.convex_hull(bm, input=bm.verts[:])
    bmesh.ops.delete(bm, geom=list({v for v in res["geom_interior"] + res["geom_unused"] if isinstance(v, bmesh.types.BMVert)}), context="VERTS")
    bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(9), verts=bm.verts[:], edges=bm.edges[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    if bevel: bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=1, affect="EDGES", profile=.5, clamp_overlap=True)
    bm.verts.index_update()
    v, f = [x.co.copy() for x in bm.verts], [[x.index for x in p.verts] for p in bm.faces]
    bm.free()
    return b.mesh(v, f, loc, rot, **k)

def arc_block(b, r0, r1, z0, z1, a0, a1, **k):
    """Stone of a round wall between two radii, heights and angles (radians)."""
    v = [(r*math.cos(a), r*math.sin(a), z) for z in (z0, z1) for r, a in ((r0, a0), (r1, a0), (r1, a1), (r0, a1))]
    return b.mesh(v, [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], **k)


# ---- vegetation
@prop("Tree_A", sharp=12)
def tree_a(b):
    plant(b, b.tube([(0, 0, 0), (.01, 0, .14), (-.07, .02, .5), (-.09, .02, .9), (.0, 0, 1.3), (.09, -.01, 1.7), (.06, 0, 2.2)],
           [.19, .125, .1, .088, .08, .065, .04], n=8, mat="bark", rnd=.4), 8)
    for a, l in ((15, .36), (100, .3), (170, .34), (245, .33), (310, .29)):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        ground(b, b.tube([(0, 0, .3), (.11*c, .11*s, .12), (.22*c, .22*s, .035), (l*c, l*s, .005)], [.05, .06, .042, 0], n=5, mat="bark"))
    b.tube([(-.09, .02, .85), (-.24, .06, 1.15), (-.4, .1, 1.5)], [.06, .05, .03], n=6, mat="bark")
    b.tube([(-.02, 0, 1.2), (.2, -.09, 1.45), (.4, -.16, 1.8)], [.06, .046, .03], n=6, mat="bark")
    b.tube([(.03, 0, 1.4), (.0, .2, 1.65), (-.02, .34, 1.95)], [.05, .04, .03], n=5, mat="bark")
    # dark clumps below, light ones on top, so the layers separate from above
    for size, loc, mat, rnd in (
        ((.74, .7, .54), (-.35, .08, 1.62), "leaf_dark", .5),
        ((.74, .7, .54), (.36, -.2, 1.8), "leaf_dark", .8),
        ((.76, .68, .56), (.06, .36, 1.95), "leaf_dark", .2),
        ((1.16, 1.1, .8), (.0, -.02, 2.14), "leaf_dark", .6),
        ((.68, .62, .44), (-.34, -.06, 1.94), "leaf", .3),
        ((.64, .62, .44), (.38, -.18, 2.14), "leaf", .5),
        ((.7, .6, .46), (.1, .36, 2.32), "leaf", .15),
        ((.7, .64, .5), (-.14, -.26, 2.38), "leaf", .4),
        ((.86, .82, .62), (.03, .02, 2.68), "leaf", .9),
    ):
        b.rock(size, loc, (0, 0, b.rng.uniform(0, 360)), mat=mat, sub=2, rough=.15, flat_base=True, rnd=rnd)
    fit(b, (-.69, -.6, 0), (.69, .68, 3))

@prop("Tree_Dead", sharp=20)
def tree_dead(b):
    # two strands wound around a leaning axis
    axis = [(0, 0, 0), (-.03, .02, .25), (-.1, .02, .55), (-.06, -.02, .85), (.04, -.03, 1.12), (.07, .0, 1.4)]
    def strand(phase, r, off):
        path = []
        for i, p in enumerate(axis):
            a = phase + i*1.05; o = off*(1.25 - .16*i)
            path.append((p[0]+o*math.cos(a), p[1]+o*math.sin(a), p[2]))
        return path, [r*x for x in (1.5, 1.05, .92, .82, .74, .6)]
    for ph, r in ((0, .115), (math.pi, .1)):
        p, rs = strand(ph, r, .062); plant(b, b.tube(p, rs, n=7, mat="bark_dead", rnd=.35 if ph else .65), 7)
    for a, l in ((20, .4), (95, .33), (160, .42), (230, .36), (300, .4)):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        ground(b, b.tube([(0, 0, .26), (.13*c, .13*s, .13), (.26*c+.02*s, .26*s-.02*c, .04), (l*c, l*s, .004)], [.05, .06, .04, 0], n=5, mat="bark_dead"))

    def limb(p, yaw, pitch, length, r, segs=5, curl=16, twist=14, twigs=0, n=6):
        """Tapering branch that kinks sideways and claws upward; twigs start inside it."""
        p = Vector(p); pts, rs = [p.copy()], [r]
        for i in range(segs):
            yaw += (twist if i % 2 else -twist)*b.rng.uniform(.7, 1.4); pitch += curl*b.rng.uniform(.3, 1.6)*(-.6 if i == 1 else 1)
            y, t = math.radians(yaw), math.radians(min(pitch, 100))
            p = p + Vector((math.cos(y)*math.cos(t), math.sin(y)*math.cos(t), math.sin(t)))*length/segs
            pts.append(p.copy()); rs.append(r*(1 - (i+1)/segs)**.75 if i < segs-1 else 0)
        b.tube(pts, rs, n=n, mat="bark_dead")
        for j in range(twigs):
            i = 1 + j % (segs-2) + (1 if twigs < 3 else 0); i = min(i, segs-1); side = 1 if j % 2 else -1
            limb(pts[i], yaw + side*b.rng.uniform(40, 70), b.rng.uniform(5, 40), length*b.rng.uniform(.36, .48), max(rs[i]*.75, .018), 3, 22, 18, 0, 4)

    limb((.03, -.01, 1.25), 10, 62, 1.2, .078, 6, 5, 22, 4)
    limb((-.05, .0, 1.0), 175, 32, .95, .07, 5, 14, 16, 3)
    limb((.03, -.03, 1.12), 300, 28, .8, .06, 5, 15, 16, 3)
    limb((.05, .0, 1.32), 75, 38, .85, .058, 5, 13, 16, 3)
    limb((-.09, .01, .66), 230, 18, .6, .05, 5, 16, 14, 2)
    limb((.05, -.01, 1.3), 140, 55, .85, .055, 5, 8, 16, 2)
    fit(b, (-.68, -.68, 0), (.68, .68, 2.5))

@prop("Bush", sharp=12)
def bush(b):
    for size, loc, mat, rnd in (
        ((.42, .4, .36), (-.08, .08, .19), "leaf_dark", .4),
        ((.34, .32, .28), (.14, .06, .15), "leaf_dark", .8),
        ((.34, .3, .26), (-.05, -.14, .13), "leaf_dark", .2),
        ((.32, .3, .26), (-.03, .05, .38), "leaf", .9),
        ((.24, .22, .2), (.16, -.06, .27), "leaf", .3),
    ):
        b.rock(size, loc, (0, 0, b.rng.uniform(0, 360)), mat=mat, sub=2, rough=.26, flat_base=True, rnd=rnd)
    b.rock((.2, .18, .16), (-.17, -.1, .27), mat="leaf", sub=1, rough=.2, rnd=.6)
    b.rock((.16, .16, .13), (.16, -.17, .075), mat="leaf", sub=1, rough=.2, rnd=.5)
    fit(b, (-.3, -.3, 0), (.3, .3, .5))

@prop("Grass_Tuft", sharp=20)
def grass_tuft(b):
    for i in range(22):
        a = i*2.4; k = (i/21)**.7; r = .055*k; lean = .02 + .085*k; h = .25 - .12*k + b.rng.uniform(-.03, 0)
        c, s = math.cos(a), math.sin(a)
        b.tube([(c*r, s*r, 0), (c*(r+lean*.25), s*(r+lean*.25), h*.5), (c*(r+lean), s*(r+lean), h)], [.019, .017, 0],
               n=3, mat="grass", caps=False)
    fit(b, (-.148, -.148, 0), (.148, .148, .25))


# ---- rocks
@prop("Rock_A", sharp=12)
def rock_a(b):
    boulder(b, (.84, .76, .78), (-.05, .08, 0), 20, .02, mat="stone", rnd=.6)
    boulder(b, (.54, .44, .42), (.2, -.23, 0), 13, .015, mat="stone", rnd=.25)
    boulder(b, (.24, .2, .16), (-.27, -.32, 0), 9, 0, mat="stone", rnd=.8)

@prop("Rock_B", sharp=12)
def rock_b(b):
    boulder(b, (.42, .4, .4), (-.03, .03, 0), 18, .012, mat="stone", rnd=.45)
    boulder(b, (.2, .18, .14), (.14, -.15, 0), 10, .008, mat="stone", rnd=.8)

@prop("Gravestone")
def gravestone(b):
    b.box((.4, .2, .1), (0, 0, .05), mat="stone_dark", bevel=.012, taper=(.94, .9), rnd=.4)
    pts = [(-.155, .08), (.155, .08), (.16, .42)] + [(.16*math.cos(a), .42+.18*math.sin(a)) for a in (math.radians(x) for x in (25, 50, 75, 105, 130, 155))] + [(-.16, .42)]
    head = list(b.prism(pts, .095, (0, .01, 0), mat="stone", bevel=.012, rnd=.6))
    # raised skull and epitaph lines, sunk into the face
    y = -.041
    skull = [(-.045, .345), (.045, .345), (.05, .395), (.085, .415), (.092, .47), (.065, .525), (0, .545), (-.065, .525), (-.092, .47), (-.085, .415), (-.05, .395)]
    head += b.prism(skull, .034, (0, y, 0), mat="stone_light", bevel=.006, rnd=.8)
    for s in (-1, 1):
        head += b.prism([(.016*s, .435), (.05*s, .422), (.068*s, .45), (.056*s, .482), (.022*s, .474)], .044, (0, y, 0), mat="coal", rnd=.3)
        head += b.box((.012, .044, .034), (.018*s, y, .366), mat="coal", rnd=.3)
    head += b.prism([(-.013, .402), (.013, .402), (0, .43)], .044, (0, y, 0), mat="coal", rnd=.3)
    for z, w in ((.27, .2), (.215, .15), (.16, .18)):
        head += b.box((w, .016, .02), (b.rng.uniform(-.01, .01), y, z), mat="stone_dark", rnd=.1)
    b.warp(head, lambda v: (v.x + .035*(v.z-.08), v.y + .06*(v.z-.08), v.z - .02*v.x))
    for size, loc in (((.12, .07, .06), (-.13, -.05, .115)), ((.08, .06, .045), (-.07, -.055, .11)), ((.1, .06, .05), (.14, .06, .11))):
        b.rock(size, loc, mat="leaf_dark", sub=1)
    fit(b, (-.2, -.1, 0), (.2, .1, .6))


# ---- town
@prop("Well")
def well(b):
    b.lathe([(.39, 0), (.39, .395), (.28, .395), (.28, .1)], mat="mortar", n=18)
    b.cyl(.29, .02, (0, 0, .2), mat="water", n=14, skip="-z", rnd=.6)
    n = 9
    for c, (z0, z1) in enumerate(((0, .2), (.212, .4))):
        for i in range(n):
            a = 2*math.pi*(i + .5*c)/n; j = b.rng.uniform(-.008, .008)
            arc_block(b, .268, .42+j, z0, z1, a+.025, a+2*math.pi/n-.025, mat="stone")
    for i in range(10):
        a = 2*math.pi*(i+.25)/10; j = b.rng.uniform(-.006, .006)
        arc_block(b, .255, .455+j, .39, .475+j, a+.018, a+2*math.pi/10-.018, mat="stone_light")
    for s in (-1, 1):
        b.box((.08, .08, .82), (.35*s, 0, .85), mat="wood_dark")
        beam(b, (.35*s, -.26, 1.12), (.35*s, .26, 1.12), .06, .06, mat="wood_dark")
        for t in (-1, 1): beam(b, (.35*s, .02*t, .95), (.35*s, .2*t, 1.12), .045, .045, mat="wood_dark")
    # windlass, crank on +X
    b.cyl(.032, .86, (0, 0, .82), (0, 90, 0), "wood", n=8)
    b.cyl(.062, .24, (0, 0, .82), (0, 90, 0), "rope", n=8)
    b.box((.03, .045, .17), (.425, 0, .76), mat="iron")
    b.cyl(.02, .09, (.454, 0, .695), (0, 90, 0), "wood_light", n=6)
    b.tube([(.05, -.06, .82), (.05, -.06, .62)], .013, n=5, mat="rope", caps=False)
    b.lathe([(0, .40), (.07, .40), (.092, .56), (.074, .56), (.06, .45), (0, .45)], (.05, -.06, 0), mat="wood", n=9)
    b.torus(.086, .01, (.05, -.06, .51), n=9, m=4)
    b.tube([(-.035, -.06, .55), (0, -.06, .625), (.05, -.06, .645), (.1, -.06, .625), (.135, -.06, .55)], .012, n=4)
    # shingled gable, ridge along X
    pitch = 42; c, s = math.cos(math.radians(pitch)), math.sin(math.radians(pitch)); top = 1.445
    for side in (-1, 1):
        beam(b, (-.44, side*.21, top-.21*s/c-.04), (.44, side*.21, top-.21*s/c-.04), .36/c*.92, .02, roll=-side*pitch, mat="wood_dark")
        for row in range(3):
            d = .43 - row*.155; cols = 5 + row % 2; w = .96/cols
            for i in range(cols):
                l = .19 + b.rng.uniform(-.012, .02); m = d - l/2
                b.box((w-.01, l, .028), (-.48+w*(i+.5), side*m*c, top - m*s - .004 + b.rng.uniform(0, .006)),
                      (side*-(pitch-6), 0, b.rng.uniform(-2, 2)), "wood")
    b.box((1, .07, .06), (0, 0, top+.01), mat="wood_dark", bevel=.012)

@prop("Cart")
def cart(b):
    wx, wr = .3, .31
    for s in (-1, 1):
        # one-piece shafts: level under the bed, rising to the grips
        beam(b, (.93, .25*s, .35), (-.34, .25*s, .35), .06, .06, mat="wood_dark")
        beam(b, (-.31, .25*s, .345), (-.86, .25*s, .49), .051, .055, mat="wood_dark")
        beam(b, (-.84, .25*s, .485), (-.99, .25*s, .525), .062, .064, mat="leather")
        beam(b, (-.22, .25*s, .36), (-.27, .25*s, 0), .044, .05, mat="wood_dark")
        # wheel
        y = .41*s; w = b.rng.uniform(0, 60)
        b.lathe([(wr-.04, -.032), (wr, -.032), (wr, .032), (wr-.04, .032)], (wx, y, wr), (90, 0, 0), "iron", n=16)
        b.lathe([(wr-.03, .026), (wr-.095, .026), (wr-.095, -.026), (wr-.03, -.026)], (wx, y, wr), (90, 0, 0), "wood", n=16)
        for i in range(3): b.box((2*wr-.16, .034, .045), (wx, y+.002*i, wr), (0, w+60*i, 0), "wood_light")
        b.cyl(.06, .13, (wx, y+.01*s, wr), (90, 0, 0), "wood_dark", n=8, bevel=.012)
        b.cyl(.028, .02, (wx, y+.08*s, wr), (90, 0, 0), "iron", n=6)
        # side boards and stakes
        for k in range(2):
            b.box((1.24, .03, .125), (.31, (.315+.02*k)*s, .475+.135*k), (-6*s, b.rng.uniform(-.6, .6), 0), "wood", bevel=.008)
        for x in (-.2, .31, .82):
            b.box((.055, .035, .33), (x, .355*s, .525), (-6*s, 0, 0), "wood_dark")
    b.box((.05, .7, .05), (wx, 0, wr), mat="iron")
    beam(b, (-.86, -.27, .49), (-.86, .27, .49), .045, .045, mat="wood")
    for i in range(6):
        b.box((.2, .6, .035), (-.21+.208*i, 0, .395+b.rng.uniform(0, .006)), (0, 0, b.rng.uniform(-.8, .8)), "wood_light", bevel=.006)
    for x, k in ((-.3, 1), (.92, 2)):       # low headboard, full tailboard
        for j in range(k): b.box((.032, .62+.03*j, .125), (x, 0, .475+.135*j), (0, 0, 0), "wood", bevel=.008)
    for y in (-.17, .17): b.box((.03, .05, .27), (.945, y, .52), mat="wood_dark")
    ground(b, range(len(b.verts)))

# The awning is a second file on the same origin: these place the frame it lies on.
POST_X, FRONT_Y, BACK_Y, FRONT_Z, BACK_Z = .9, -.36, .4, 1.5, 1.9
CLOTH_FRONT, CLOTH_BACK, CLOTH_GAP = -.465, .485, .004
SLOPE = (BACK_Z-FRONT_Z)/(BACK_Y-FRONT_Y)
def frame_top(y):
    """Height of the plane through the tops of the awning frame."""
    return FRONT_Z + (y-FRONT_Y)*SLOPE

@prop("Market_Stall")
def market_stall(b):
    tilt = math.degrees(math.atan(SLOPE)); drop = .03/math.cos(math.radians(tilt))
    for s in (-1, 1):
        for y in (FRONT_Y, BACK_Y):
            h = frame_top(y) - .045
            b.box((.075, .075, h), (POST_X*s, y, h/2), mat="wood_dark")
        y0, y1 = FRONT_Y-.07, BACK_Y+.07
        beam(b, (POST_X*s, y0, frame_top(y0)-drop), (POST_X*s, y1, frame_top(y1)-drop), .06, .06, mat="wood")
        for y, z in ((FRONT_Y, 1.2), (BACK_Y, 1.55)):
            beam(b, (POST_X*s, y, z), ((POST_X-.24)*s, y, frame_top(y)-.07), .045, .045, mat="wood_dark")
        beam(b, (POST_X*s, FRONT_Y, .28), (POST_X*s, BACK_Y, .28), .045, .06, mat="wood_dark")
        for i in range(2): b.box((.03, .16, .44), (.86*s, -.3+.165*i, .27), mat="wood")
    for y in (FRONT_Y, BACK_Y):
        b.box((1.9, .055, .055), (0, y, frame_top(y)-drop-.006), (tilt, 0, 0), "wood")
    b.box((1.8, .04, .07), (0, BACK_Y, .28), mat="wood_dark")
    # counter
    for i in range(3):
        b.box((1.97+b.rng.uniform(-.03, .01), .142, .05), (0, -.42+.147*i, .525+b.rng.uniform(-.003, .003)), mat="wood_light", bevel=.009)
    for i in range(9):
        b.box((.193, .028, .46), (-.8+.2*i, -.415+b.rng.uniform(-.004, .004), .27), (0, b.rng.uniform(-.7, .7), 0), "wood", taper=(.97, 1))
    b.box((1.7, .02, .44), (0, -.395, .27), mat="wood_dark")
    b.box((1.8, .025, .06), (0, -.438, .43), mat="wood_dark"); b.box((1.8, .025, .06), (0, -.438, .1), mat="wood_dark")
    # trays of produce, tipped toward the customer
    for cx, mat, size, cols in ((-.6, "cloth_red", .098, 4), (-.08, "leaf", .15, 3), (.44, "ember", .115, 3)):
        w, d = .46, .29; tray = []
        tray += b.box((w-.01, d-.01, .02), (0, 0, .018), mat="wood_dark")
        for t in (-1, 1):
            tray += b.box((w, .022, .085), (0, t*d/2, .045), mat="wood")
            tray += b.box((.022, d-.01, .085), (t*w/2, 0, .045), mat="wood")
        rows = 2
        for r in range(rows):
            for i in range(cols):
                x = (i-(cols-1)/2)*(w-.03)/cols + b.rng.uniform(-.008, .008); y = (r-.5)*.128
                tray += b.rock((size*1.05, size*1.0, size), (x, y, .055+size*.2), (0, 0, b.rng.uniform(0, 90)), mat, sub=1, rough=.08)
        ca, sa = math.cos(.2), math.sin(.2)
        b.warp(tray, lambda v, cx=cx: (v.x+cx, v.y*ca-v.z*sa-.27, .575+v.y*sa+v.z*ca))
        b.box((w-.04, .03, .07), (cx, -.15, .575), mat="wood_dark")
    # scale weights and a sack on the ground behind
    b.cyl(.05, .07, (.8, -.3, .58), mat="iron", n=8, bevel=.01)
    b.cyl(.032, .05, (.8, -.19, .57), mat="iron", n=8)
    b.lathe([(.13, 0), (.17, .1), (.15, .24), (.05, .33), (.08, .39), (0, .37)], (-.55, .2, 0), mat="burlap", n=9)
    b.torus(.055, .016, (-.55, .2, .33), mat="rope", n=8, m=4)

@prop("Market_Stall_Awning", sharp=30)
def market_stall_awning(b):
    n, half, thick, segs = 8, .985, .018, 5
    inner = half*(1 - 2/n); y0, y1 = FRONT_Y+.035, BACK_Y-.035     # the sag starts clear of rafters and rails
    ys = [CLOTH_FRONT] + [y0 + (y1-y0)*i/(segs-2) for i in range(segs-1)] + [CLOTH_BACK]
    def under(x, y):
        """Cloth underside: on the frame at rails and rafters, sagging between them."""
        u, t = (x/inner+1)/2, (y-y0)/(y1-y0)
        sag = .06*math.sin(math.pi*u)*math.sin(math.pi*t) if 0 < u < 1 and 0 < t < 1 else 0
        return frame_top(y) + CLOTH_GAP - sag
    for i in range(n):
        x0, x1 = -half + 2*half*i/n, -half + 2*half*(i+1)/n; rnd = .95 if i % 2 else .05
        v = [(x, y, under(x, y)+t) for y in ys for x, t in ((x0, 0), (x1, 0), (x1, thick), (x0, thick))]; f = [(0, 1, 2, 3)]
        for j in range(segs):
            p, q = 4*j, 4*j+4
            f += [(p+3, p+2, q+2, q+3), (p+1, p, q, q+1)]
            if i == 0: f.append((p, p+3, q+3, q))
            if i == n-1: f.append((p+2, p+1, q+1, q+2))
        e = 4*segs; f.append((e+3, e+2, e+1, e))
        b.mesh(v, f, mat="cloth_neutral", rnd=rnd)
        w, c = (x1-x0)/2-.004, (x0+x1)/2; top = under(c, CLOTH_FRONT)+thick-.002
        pts = [(-w, top), (-w, top-.12), (-w*.6, top-.175), (0, top-.195), (w*.6, top-.175), (w, top-.12), (w, top)]
        b.prism(pts, .02, (c, CLOTH_FRONT-.008, 0), (0, 0, 0), "cloth_neutral", rnd=rnd)

@prop("Signpost")
def signpost(b):
    b.box((.1, .1, 1.42), (0, .03, .71), (0, 1.2, 0), "wood_dark", taper=(.85, .85), bevel=.012)
    b.box((.13, .13, .05), (.015, .03, 1.42), mat="wood_dark", taper=(.9, .9)); b.cyl(.075, .06, (.015, .03, 1.47), (0, 0, 45), "wood_dark", r2=0, n=4, skip="-z")
    for z, s, yaw, tilt, l in ((1.2, 1, 7, -3, .44), (.93, -1, 5, -4, .42)):
        pts = [(-.24*s, -.09), ((l-.13)*s, -.09), ((l-.13)*s, -.125), (l*s, 0), ((l-.13)*s, .125), ((l-.13)*s, .09), (-.24*s, .09), (-.2*s, .02)]
        idx = list(b.prism(pts, .045, mat="wood_light" if s > 0 else "wood", bevel=.008))
        for dz, x0, x1 in ((.028, -.1, .22), (-.03, -.1, .14)):    # painted lettering strokes
            idx += b.box((x1-x0, .012, .022), ((x0+x1)/2*s, -.0235, dz), mat="wood_dark", rnd=0)
        for dz in (-.055, .055): idx += b.cyl(.013, .016, (-.0*s, -.026, dz+.0), (90, 0, 0), "iron", n=5)
        a, t = math.radians(yaw*s), math.radians(tilt*s)
        def place(v, a=a, t=t, z=z):
            x, h = v.x*math.cos(t)-v.z*math.sin(t), v.x*math.sin(t)+v.z*math.cos(t)
            return (x*math.cos(a)-v.y*math.sin(a), x*math.sin(a)+v.y*math.cos(a)-.035, h+z)
        b.warp(idx, place)
    for a, r in ((20, .085), (110, .085), (200, .09), (290, .08)):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        b.rock((.12, .1, .1), (c*r, .03+s*r*.8, .045), (0, 0, a), "stone", sub=1, flat_base=True)
    ground(b, range(len(b.verts)))

@prop("Hanging_Sign")
def hanging_sign(b):
    b.box((.13, .035, .68), (0, -.0175, .34), mat="wood_dark", bevel=.008, skip="+y")
    b.box((.08, .02, .12), (0, -.042, .6), mat="iron"); b.box((.08, .02, .1), (0, -.042, .3), mat="iron")
    beam(b, (0, -.03, .62), (0, -.62, .62), .04, .045, mat="iron")
    b.tube([(0, -.04, .3), (0, -.1, .34), (0, -.13, .44), (0, -.17, .54), (0, -.25, .605)], .018, n=5)
    b.tube([(0, -.6, .62), (0, -.655, .625), (0, -.678, .66), (0, -.65, .685), (0, -.62, .665)], [.022, .02, .018, .016, .012], n=5)
    # board hangs in the YZ plane, readable from both sides
    cy, w = -.41, .21
    out = [(-w, .5), (-w, .2), (-w*.55, .1), (0, .05), (w*.55, .1), (w, .2), (w, .5)]
    b.prism(out, .05, (0, cy, 0), (0, 0, 90), "wood_dark", bevel=.007, rnd=.3)
    inn = [(x*.84, .285+(z-.285)*.84) for x, z in out]
    b.prism(inn, .066, (0, cy, 0), (0, 0, 90), "cloth_green", rnd=.2)
    # tankard on both faces
    b.prism([(-.095, .39), (-.085, .17), (.055, .17), (.065, .39)], .088, (0, cy, 0), (0, 0, 90), "gold", rnd=.6)
    b.prism([(-.112, .375), (.082, .375), (.09, .42), (.045, .45), (-.01, .43), (-.06, .455), (-.115, .425)], .1, (0, cy, 0), (0, 0, 90), "cloth_neutral", rnd=.9)
    b.prism([(.05, .345), (.14, .345), (.14, .205), (.045, .205), (.045, .24), (.105, .24), (.105, .31), (.05, .31)], .08, (0, cy, 0), (0, 0, 90), "gold", rnd=.3)
    for y in (cy-.14, cy+.14):
        b.torus(.034, .01, (0, y, .578), (0, 90, 0), n=8, m=3)
        b.torus(.026, .01, (0, y, .522), (90, 0, 0), n=6, m=3)

@prop("Lamp_Post")
def lamp_post(b):
    b.cyl(.2, .1, (0, 0, .05), (0, 0, 22.5), "stone", r2=.185, n=8, bevel=.015)
    b.cyl(.13, .12, (0, 0, .155), (0, 0, 22.5), "stone_light", r2=.1, n=8, skip="-z")
    b.lathe([(.075, .2), (.075, .3), (.045, .36), (.036, .9), (.058, .92), (.058, .97), (.034, .99), (.03, 1.46), (.05, 1.49), (.11, 1.53), (.11, 1.57), (0, 1.57)], mat="iron", n=8)
    # ladder bar
    b.cyl(.02, .3, (0, 0, 1.38), (0, 90, 0), "iron", n=6)
    # open lantern, wider at the top, so the flame shows
    for x in (-1, 1):
        for y in (-1, 1): beam(b, (.082*x, .082*y, 1.555), (.125*x, .125*y, 1.8), .027, .027, mat="iron")
    b.cyl(.04, .1, (0, 0, 1.615), mat="wax", r2=.034, n=7, skip="-z")
    b.box((.31, .31, .035), (0, 0, 1.805), mat="iron", rnd=.7)
    b.cyl(.23, .13, (0, 0, 1.885), (0, 0, 45), "iron", r2=.05, n=4, rnd=.35)
    b.lathe([(.03, 1.94), (.034, 1.965), (0, 2)], mat="gold", n=6)
    b.empty("Flame", (0, 0, 1.69))

@prop("Hay_Bale")
def hay_bale(b):
    xs = [-.485, -.25, -.08, .1, .26, .485]
    for x0, x1 in zip(xs, xs[1:]):
        b.box((x1-x0+.006, .462+b.rng.uniform(-.018, .012), .382+b.rng.uniform(-.016, .004)), ((x0+x1)/2, b.rng.uniform(-.004, .004), .192), mat="hay", bevel=.024, jitter=.004)
    for x in (-.25, .26):
        y, z, c = .234, .388, .03
        b.tube([(x, -y+c, z), (x, y-c, z), (x, y, z-c), (x, y, .03), (x, y-c, .012), (x, -y+c, .012), (x, -y, .03), (x, -y, z-c)], .017, n=4, mat="rope", closed=True)
    for i in range(34):
        side = i % 6; u, v = b.rng.uniform(-.44, .44), b.rng.uniform(.04, .34); a = b.rng.uniform(-.05, .05)
        if side < 2: p = Vector((u, b.rng.uniform(-.2, .2), .372)); q = p + Vector((b.rng.choice((-.08, .08)), a, .024))
        elif side < 4: s = 1 if side == 2 else -1; p = Vector((u, .22*s, v)); q = p + Vector((a*1.4, .03*s, b.rng.choice((-.05, .05))))
        else: s = 1 if side == 4 else -1; p = Vector((.47*s, b.rng.uniform(-.2, .2), v)); q = p + Vector((.032*s, a*1.2, a))
        b.tube([p, q], [.013, 0], n=3, mat="hay", caps=False, rnd=b.rng.choice((0, 1)))
    ground(b, range(len(b.verts)))
    fit(b, (-.5, -.25, 0), (.5, .25, .4))
