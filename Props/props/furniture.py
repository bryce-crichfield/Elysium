"""Furniture. Chair, bench and tables share plank thickness, strap and leg sizes so they read as a set."""
import math
from kit import prop

# ---- shared
def side(b, pts, thick, x, **k):
    """Prism from a side profile [(y, z), ...], `thick` wide, centered on x."""
    return b.prism(pts, thick, (x, 0, 0), (0, 0, 90), **k)

def planks_x(b, length, width, n, top, thick, mat="wood", cx=0, cy=0, gap=.007, wob=.012, bevel=.01, rot=.25):
    """n planks running along X, side by side in Y, with uneven ends and heights."""
    w = width/n
    for i in range(n):
        l = length - b.rng.uniform(0, 2*wob)
        b.box((l, w-gap, thick), (cx+b.rng.uniform(-1, 1)*(length-l)/2, cy-width/2+w*(i+.5), top-thick/2-b.rng.uniform(0, .004)),
              (0, 0, b.rng.uniform(-rot, rot)), mat, bevel=bevel, rnd=(i*.37+b.rng.uniform(0, .3)) % 1)

def leg(b, p0, p1, r0, r1, n=6, mat="wood_dark", **k):
    """Tapered leg; its foot is cut level at z=0."""
    s = b.tube([p0, p1], [r0, r1], n=n, mat=mat, **k)
    b.warp(s, lambda v: (v.x, v.y, 0 if v.z < r0*.9 else v.z))

BOOKS = ["cloth_red", "leather", "cloth_blue", "cloth_green", "leather", "cloth_red", "cloth_neutral", "cloth_blue"]

def book(b, w, d, h, x, front, z, mat, band):
    b.box((w, d, h), (x, front+d/2, z+h/2), mat=mat, skip="-z +y")
    if band:
        b.box((w-.01, .012, .022), (x, front+.001, z+h*.76), mat="gold", skip="-z +y")

def books(b, x0, x1, z, front, back, hmax, lean=0):
    """Row of upright books filling x0..x1; the last `lean` of them slump against the row."""
    r = b.rng; x = x0; i = r.randrange(8); room = .085*lean
    while True:
        w = r.uniform(.036, .06)
        if x+w > x1-room: break
        book(b, w-.003, back-front-r.uniform(0, .035), hmax*r.uniform(.74, 1), x+w/2, front+r.uniform(0, .015), z-.002, BOOKS[i % 8], r.random() < .4)
        x += w; i += r.choice((1, 1, 2, 3))
    for q in range(lean):
        w, h, t = .042, hmax*r.uniform(.78, .88), math.radians(r.uniform(13, 18))
        ex, ez = h*math.sin(t)+w*math.cos(t), h*math.cos(t)+w*math.sin(t)
        b.box((w, back-front-.03, h), (x+ex/2, (front+back)/2+.006*q, z+ez/2-.002), (0, -math.degrees(t), 0), BOOKS[i % 8])
        x += w/math.cos(t)+.003; i += 1

def book_pile(b, x, y, z, n):
    for i in range(n):
        w, d, h, a = .19-.015*i, .15-.01*i, .038, b.rng.uniform(-14, 14)
        b.box((w, d, h), (x, y, z+h*(i+.5)), (0, 0, a), BOOKS[(i*3+n) % 8], rnd=.3+.2*i)
        b.box((w-.02, d+.004, h-.016), (x, y, z+h*(i+.5)), (0, 0, a), "paper")

def jar(b, x, y, z, r, h, mat="clay", lid="wood_light", n=8):
    b.lathe([(r*.7, -.002), (r, h*.3), (r*.95, h*.6), (r*.55, h*.8), (r*.7, h*.9)], (x, y, z), mat=mat, n=n)
    b.cyl(r*.72, h*.12, (x, y, z+h*.94), mat=lid, n=n, skip="-z")

def ngon(r, n, a0=0): return [(r*math.cos(a0+2*math.pi*i/n), r*math.sin(a0+2*math.pi*i/n)) for i in range(n)]

# ---- tables and seats
@prop("Table_Long")
def table_long(b):
    planks_x(b, 1.94, .88, 5, .443, .065)
    for x in (-.8, .8):                                   # iron straps over the planks
        b.box((.055, .896, .077), (x, 0, .4115), mat="iron", bevel=.006)
        for y in (-.35, -.175, 0, .175, .35): b.cyl(.013, .008, (x, y, .452-.003), mat="iron", n=6, r2=.007, rnd=1, skip="-z")
    for x in (-.62, .62):
        b.box((.1, .78, .06), (x, 0, .352), mat="wood_dark", bevel=.01)
        side(b, [(-.38, 0), (-.38, .045), (-.3, .085), (.3, .085), (.38, .045), (.38, 0), (.27, 0), (.23, .022), (-.23, .022), (-.27, 0)], .11, x, mat="wood_dark")
        for s in (-1, 1):
            side(b, [(s*.27, .07), (s*.17, .07), (s*.13, .33), (s*.25, .33)], .075, x, mat="wood")
        b.box((.05, .34, .07), (x, 0, .2), mat="wood_dark")
        b.box((.03, .05, .13), (x+math.copysign(.068, x), 0, .2), (0, 0, 0), "wood_light", taper=(1, 1.4))
    b.box((1.44, .055, .08), (0, 0, .2), mat="wood", bevel=.009)

@prop("Table_Round")
def table_round(b):
    R = .447; n = 5; w = 2*R/n
    for i in range(n):
        y0, y1 = -R+w*i+.0015, -R+w*(i+1)-.0015
        def arc(sgn):
            ys = [y0, (y0+y1)/2, y1] if i in (0, n-1) else [y0, y1]
            return [(sgn*math.sqrt(max(R*R-y*y, 0)), y) for y in ys]
        pts = arc(1)+arc(-1)[::-1]
        b.prism([(x, -y) for x, y in pts], .05, (0, 0, .418-b.rng.uniform(0, .004)), (90, 0, 0), "wood", rnd=(i*.41+.1) % 1)
    b.lathe([(.43, .388), (.46, .388), (.46, .443), (.452, .45), (.43, .45), (.43, .388)], mat="wood_dark", n=16, rnd=.6)
    b.box((.78, .08, .045), (0, 0, .374), mat="wood_dark"); b.box((.08, .78, .045), (0, 0, .371), mat="wood_dark")
    b.lathe([(.1, .03), (.1, .1), (.06, .15), (.085, .23), (.055, .3), (.1, .36)], mat="wood", n=8, rnd=.5)
    for a in range(4):
        b.prism([(.05, .05), (.05, .15), (.13, .13), (.3, .06), (.34, .05), (.34, 0), (.25, 0), (.2, .035)], .075, (0, 0, 0), (0, 0, 45+90*a), "wood_dark")

@prop("Chair")
def chair(b):
    w = .118
    for i in range(3):
        b.box((w-.005, .36, .042), ((i-1)*w, -.018, .25-b.rng.uniform(0, .003)), (0, 0, b.rng.uniform(-.5, .5)), "wood", bevel=.009, rnd=(.2, .85, .5)[i])
    for x in (-.165, .165):
        side(b, [(.12, 0), (.175, 0), (.165, .27), (.2, .53), (.185, .55), (.155, .54), (.112, .27)], .056, x, mat="wood_dark", bevel=.007)
        b.box((.056, .056, .235), (x, -.165, .1175), mat="wood_dark", taper=(1.1, 1.1), skip="-z")
        b.box((.035, .28, .038), (x, -.01, .1), mat="wood")
    b.box((.37, .032, .045), (0, -.17, .212), mat="wood_dark"); b.box((.31, .03, .035), (0, -.01, .1), mat="wood")
    b.prism([(-.19, .43), (-.2, .5), (-.1, .54), (0, .552), (.1, .54), (.2, .5), (.19, .43), (0, .445)], .036, (0, .145, 0), (-4, 0, 0), "wood", bevel=.007, rnd=.75)
    for i, x in enumerate((-.085, 0, .085)):
        b.box((.052, .022, .2), (x, .152, .355), (-7, 0, b.rng.uniform(-2, 2)), "wood", rnd=(.3, .6, .15)[i])

@prop("Bench")
def bench(b):
    planks_x(b, 1.9, .35, 2, .243, .055)
    for x in (-.78, .78):
        b.box((.05, .364, .067), (x, 0, .2165), mat="iron", bevel=.005)
        for y in (-.11, .11): b.cyl(.013, .008, (x, y, .249), mat="iron", n=6, r2=.007, rnd=1, skip="-z")
    for x in (-.6, .6):
        b.box((.09, .31, .035), (x, 0, .176), mat="wood_dark")
        side(b, [(-.16, 0), (-.12, .165), (.12, .165), (.16, 0), (.075, 0), (.045, .05), (-.045, .05), (-.075, 0)], .065, x, mat="wood_dark")
        b.box((.03, .045, .085), (x+math.copysign(.046, x), 0, .115), mat="wood_light", taper=(1, 1.3))
    b.box((1.36, .04, .055), (0, 0, .115), mat="wood")

@prop("Stool")
def stool(b):
    b.lathe([(0, .19), (.125, .19), (.15, .205), (.15, .237), (.138, .25), (.115, .25), (.085, .243), (0, .241)], mat="wood", n=12, rnd=.6)
    for i in range(3):
        a = math.radians(-90+120*i); c, s = math.cos(a), math.sin(a)
        leg(b, (.118*c, .118*s, .012), (.075*c, .075*s, .2), .019, .027)
        b.cyl(.021, .02, (.07*c, .07*s, .2385), mat="wood_light", n=6, skip="-z", rnd=.8)
        d = math.radians(30+120*i)
        P = lambda q: (.1*math.cos(q), .1*math.sin(q), .085)
        b.tube([P(a), P(a+math.radians(120))], .0135, n=5, mat="wood", caps=False)

# ---- bed
def _drape(b, y0, y1, ny, off, mat, ends="", rnd=.5, hem=.17):
    """Cloth strip over the mattress and side rails. ends: 'a'/'b' closes the y0/y1 edge."""
    def ring(y, o):
        w = lambda s: .008*math.sin(y*17+s*2.1)
        out = [(-.462+(.012 if o < 0 else 0), hem+.012), (-.474-o+w(1)*.6, hem+w(2)), (-.472-o, .29), (-.45-o*.7, .335+o), (-.38, .358+o+w(0)*.4),
               (-.2, .364+o+w(1)), (0, .368+o+w(3)*.7), (.2, .364+o+w(4))]
        return [(x, y, z) for x, z in out] + [(-x, y, z+(w(5) if i > 3 else 0)*.5) for i, (x, z) in reversed(list(enumerate(out[:5])))]
    rows = [ring(y0+(y1-y0)*i/ny, off) for i in range(ny+1)]
    if "a" in ends: rows.insert(0, ring(y0, -.022))
    if "b" in ends: rows.append(ring(y1, -.022))
    m = len(rows[0]); vs = [v for r in rows for v in r]
    b.mesh(vs, [(i*m+j, i*m+j+1, (i+1)*m+j+1, (i+1)*m+j) for i in range(len(rows)-1) for j in range(m-1)], mat=mat, rnd=rnd)

def _pillow(b, sx, sy, sz, loc, rot, mat, nx=6, ny=4, **k):
    vs, fs = [], []
    for s in (1, -1):
        base = len(vs)
        for j in range(ny+1):
            for i in range(nx+1):
                u, v = 2*i/nx-1, 2*j/ny-1
                h = ((1-abs(u)**3)*(1-abs(v)**3))**.5
                pinch = 1-.07*(1-u*u)*(abs(v) == 1)
                vs.append((u*sx/2*(1-.05*(1-v*v)*(abs(u) == 1)), v*sy/2*pinch, s*h*sz/2))
        for j in range(ny):
            for i in range(nx):
                q = [base+j*(nx+1)+i, base+j*(nx+1)+i+1, base+(j+1)*(nx+1)+i+1, base+(j+1)*(nx+1)+i]
                q = q if s > 0 else q[::-1]
                if i in (0, nx-1) and j in (0, ny-1):    # split through the raised corner, or top and bottom coincide
                    c = q.index(base+(j+(j == 0))*(nx+1)+i+(i == 0)); q = q[c:]+q[:c]
                    fs += [q[:3], [q[0], q[2], q[3]]]
                else: fs.append(q)
    b.mesh(vs, fs, loc, rot, mat, **k)

@prop("Bed", sharp=50)
def bed(b):
    for x in (-.45, .45):
        b.box((.09, .09, .47), (x, .94, .235), mat="wood_dark", bevel=.012)
        b.cyl(.055, .05, (x, .94, .478), mat="wood", r2=.03, n=8, bevel=.006)
        b.box((.09, .09, .37), (x, -.94, .185), mat="wood_dark", bevel=.012)
        b.cyl(.052, .035, (x, -.94, .383), mat="wood", r2=.03, n=8)
        b.box((.045, 1.82, .12), (math.copysign(.435, x), 0, .19), mat="wood")
    for i in range(5):
        x = (i-2)*.164
        b.box((.158, .04, .3), (x, .94, .29), (0, 0, b.rng.uniform(-.6, .6)), "wood", rnd=(.3, .8, .45, .7, .2)[i])
        b.box((.158, .038, .2), (x, -.94, .22), (0, 0, b.rng.uniform(-.6, .6)), "wood", rnd=(.7, .25, .6, .35, .8)[i])
    b.prism([(-.43, .4), (-.43, .43), (-.2, .478), (0, .495), (.2, .478), (.43, .43), (.43, .4)], .066, (0, .94, 0), mat="wood_dark", bevel=.008)
    b.box((.84, .062, .05), (0, -.94, .325), mat="wood_dark", bevel=.008)
    b.box((.85, 1.83, .17), (0, 0, .262), mat="cloth_neutral", bevel=.025, rnd=.35)
    y0 = -.905
    for i, (d, n, m) in enumerate(((.2, 2, "cloth_red"), (.045, 1, "gold"), (.09, 1, "cloth_blue"), (.045, 1, "gold"), (.74, 6, "cloth_red"))):
        _drape(b, y0, y0+d, n, 0, m, "a" if i == 0 else "b" if i == 4 else "", .5); y0 += d
    _drape(b, y0-.02, y0+.14, 2, .014, "cloth_neutral", "ab", .9, .2)
    _pillow(b, .66, .33, .13, (.01, .7, .395), (9, 0, 2), "cloth_neutral", rnd=1)

# ---- wall furniture: back at y=-.1, front toward -Y
@prop("Shelf")
def shelf(b):
    zs = (.1, .42, .74, 1.0)
    for i in range(5):
        h = 1.13+.012*(2-abs(i-2))+b.rng.uniform(-.008, .008)
        b.box((.182, .02, h-.05), ((i-2)*.18, -.11-.005*(i % 2), .05+(h-.05)/2), mat="wood", rnd=(.15, .4, .05, .5, .25)[i])
    for x in (-.468, .468):
        b.box((.06, .06, 1.2), (x, -.37, .6), mat="wood_dark", bevel=.009)
        b.box((.06, .05, 1.17), (x, -.127, .585), mat="wood_dark")
        for z0, z1 in zip(zs, zs[1:]):       # diagonal side braces
            if z0 == .42: continue
            d = z1-z0-.02; b.box((.028, math.hypot(.22, d), .035), (x, -.25, (z0+z1)/2), (math.degrees(math.atan2(d, .22)), 0, 0), "wood")
        b.box((.045, .22, .04), (x, -.25, 1.12), mat="wood")
    for z in zs:
        b.box((.94, .27, .035), (0, -.255, z-.0175), mat="wood_light", rnd=b.rng.uniform(.2, .8))
        b.box((.9, .025, .05), (0, -.388, z-.022), mat="wood_dark")
    f, k = -.36, -.12
    jar(b, -.31, -.25, .1, .1, .23); jar(b, -.1, -.24, .1, .08, .17, "ceramic")
    b.box((.3, .2, .15), (.22, -.25, .174), (0, 0, 3), "wood_light", taper=(1.05, 1.05)); b.box((.27, .17, .01), (.22, -.25, .25), (0, 0, 3), "burlap")
    books(b, -.43, .12, .42, f, k, .25, 1); jar(b, .29, -.25, .42, .085, .2, "clay")
    jar(b, -.33, -.25, .74, .075, .17, "ceramic", "burlap"); books(b, -.16, .43, .74, f, k, .2)
    book_pile(b, -.25, -.25, 1.0, 3); jar(b, .08, -.25, 1.0, .075, .15, "ceramic"); jar(b, .3, -.25, 1.0, .085, .18, "clay", "burlap")

@prop("Bookcase")
def bookcase(b):
    b.box((.9, .02, 1.382), (0, -.11, .787), mat="wood_dark", rnd=0)
    for x in (-.45, .45):
        b.box((.06, .265, 1.45), (x, -.2375, .775), mat="wood_dark", rnd=.4)
        b.box((.085, .03, 1.38), (x, -.377, .79), mat="wood", bevel=.008)
        b.box((.1, .045, .06), (x, -.375, 1.45), mat="wood", bevel=.008); b.box((.1, .045, .08), (x, -.375, .15), mat="wood", bevel=.008)
        for z in (.4, 1.1): b.box((.016, .19, .54), (x+math.copysign(.027, x), -.235, z), mat="wood", rnd=.6)
    b.box((1, .3, .1), (0, -.25, .05), mat="wood_dark", bevel=.012)
    b.box((.96, .285, .05), (0, -.2425, 1.5), mat="wood_dark", bevel=.008)
    b.box((1, .3, .08), (0, -.25, 1.56), mat="wood", bevel=.014)
    zs = (.12, .4, .68, .96, 1.22)
    for i, z in enumerate(zs):
        if i: b.box((.86, .26, .032), (0, -.24, z-.016), mat="wood", rnd=.5)
    f, k = -.355, -.12; L, R = -.415, .415
    books(b, L, R, .12, f, k, .235, 1)
    books(b, L, -.04, .4, f, k, .23); book_pile(b, .09, -.25, .4, 4); books(b, .21, R, .4, f, k, .22)
    books(b, L, .3, .68, f, k, .235, 2)
    books(b, L, -.1, .96, f, k, .2); jar(b, .01, -.27, .96, .07, .17, "ceramic", "gold"); books(b, .1, R, .96, f, k, .21)
    books(b, L, R, 1.22, f, k, .22, 1)

@prop("Cabinet")
def cabinet(b):
    b.box((.9, .285, .8), (0, -.2425, .4965), mat="wood_dark", rnd=.15)
    b.box((.98, .325, .1), (0, -.2625, .05), mat="wood_dark", bevel=.012)
    b.box((.96, .325, .045), (0, -.2625, .915), mat="wood_dark", bevel=.01)
    for i in range(3): b.box((1-.004*i, .113, .06), (0, -.1585-i*.117, .968), mat="wood", bevel=.01, rnd=(.3, .8, .5)[i])
    for x in (-.445, .445):
        b.box((.07, .07, .82), (x, -.375, .5), mat="wood", bevel=.01)
        o = x+math.copysign(.008, x)
        b.box((.03, .06, .82), (o, -.132, .5), mat="wood")
        for z in (.15, .85): b.box((.028, .2, .09), (o, -.25, z), mat="wood")
        b.box((.024, .2, .07), (o, -.25, .5), mat="wood")
    for s in (-1, 1):
        c = s*.2045; r = .35+.2*s
        for i in range(2): b.box((.12, .02, .6), (c+(i-.5)*.123, -.391, .495), mat="wood", rnd=.25+.3*i)
        for x in (c-.16, c+.16): b.box((.078, .034, .77), (x, -.398, .5), mat="wood_light", bevel=.007, rnd=r)
        for z in (.155, .845): b.box((.25, .024, .08), (c, -.397, z), mat="wood_light", bevel=.006, rnd=r+.15)
        b.prism([(-.125, 0), (-.125, -.09), (0, -.045), (.125, -.09), (.125, 0)], .016, (c, -.397, .81), mat="wood_light", rnd=r+.15)
        for z in (.26, .72):                             # strap hinges
            b.prism([(-.02, -.026), (-.02, .026), (.13, .018), (.17, .032), (.2, 0), (.17, -.032), (.13, -.018)], .014, (s*.415, -.416, z), (0, 0, 180 if s > 0 else 0), "iron")
        b.box((.045, .012, .13), (s*.045, -.419, .5), mat="iron", bevel=.004)
        b.torus(.034, .0095, (s*.045, -.434, .48), (78, 0, 0), "gold", n=10, m=4)

@prop("Counter")
def counter(b):
    planks_x(b, 2, .5, 3, .5, .06, "wood_light", wob=.004, rot=.08)
    b.box((1.9, .42, .035), (0, 0, .43), mat="wood_dark")
    b.box((1.9, .42, .06), (0, 0, .03), mat="wood_dark", bevel=.01)
    for i in range(12):
        b.box((.158, .03, .38), (-.847+i*.154, -.175+.006*(i % 2), .24), (0, 0, b.rng.uniform(-.8, .8)), "wood", rnd=(i*.38+.1) % 1)
    for x in (-.93, -.31, .31, .93):
        b.box((.08, .05, .4), (x, -.195, .24), mat="wood_dark", bevel=.009)
        b.prism([(-.225, .43), (-.225, .4), (-.19, .3), (-.17, .3), (-.17, .43)], .05, (x, 0, 0), (0, 0, 90), "wood_dark")
    b.box((1.9, .035, .055), (0, -.196, .4), mat="wood_dark"); b.box((1.9, .035, .06), (0, -.196, .09), mat="wood_dark")
    for x in (-.62, 0, .62):                             # iron rosettes
        b.cyl(.045, .02, (x, -.196, .245), (90, 0, 0), "iron", n=8, r2=.028)
    for x in (-.93, .93):
        for i in range(2): b.box((.03, .185, .38), (x, -.075+i*.19, .24), mat="wood", rnd=.3+.4*i)
        b.box((.045, .4, .05), (x, 0, .4), mat="wood_dark")
        b.box((.07, .05, .4), (x, .19, .24), mat="wood_dark")
    b.box((.04, .35, .38), (.2, .02, .24), mat="wood_dark")
    b.box((1.84, .3, .03), (0, .02, .235), mat="wood", rnd=.6)
    f = .06
    jar(b, -.75, f, .06, .07, .15); jar(b, -.56, f, .06, .065, .13, "ceramic"); b.box((.32, .2, .13), (-.18, f, .125), (0, 0, -3), "wood_light")
    jar(b, -.3, f, .25, .06, .14, "clay", "burlap"); jar(b, -.13, f, .25, .055, .12, "ceramic")
    b.box((.26, .18, .1), (-.66, f, .3), (0, 0, 4), "leather", bevel=.01)
    for x in (.42, .7): b.cyl(.075, .3, (x, .03, .13), (90, 0, 0), "wood", n=10); b.torus(.075, .01, (x, .14, .13), (90, 0, 0), n=10, m=3)
    for x in (.38, .52, .66): b.cyl(.04, .09, (x, f, .294), mat="wood_light", n=8, r2=.036)

# ---- throne
@prop("Throne")
def throne(b):
    b.box((.98, .96, .08), (0, 0, .04), mat="stone_dark", bevel=.016, rnd=.3)
    b.box((.82, .8, .075), (0, .05, .115), mat="stone_dark", bevel=.014, rnd=.8)
    b.box((.26, .5, .012), (0, -.24, .155), mat="cloth_red", rnd=.3)              # runner down the steps
    b.box((.26, .012, .16), (0, -.357, .083), mat="cloth_red", rnd=.3); b.box((.26, .12, .012), (0, -.42, .082), mat="cloth_red", rnd=.3)
    b.box((.44, .5, .2), (0, .1, .24), mat="stone", bevel=.012, rnd=.4)
    b.box((.4, .03, .05), (0, -.15, .3), mat="gold", bevel=.006)
    b.box((.4, .42, .06), (0, .06, .36), mat="cloth_red", bevel=.02, rnd=.7)
    for s in (-1, 1):
        x = s*.275
        b.box((.12, .52, .3), (x, .1, .29), mat="stone", bevel=.012, rnd=.6)
        b.box((.15, .56, .05), (x, .08, .455), mat="stone_dark", bevel=.012, rnd=.9)
        b.box((.15, .11, .32), (x, -.17, .3), mat="stone_dark", bevel=.014, rnd=.5)
        b.box((.158, .118, .03), (x, -.17, .2), mat="gold")
        b.rock((.105, .125, .1), (x, -.16, .515), mat="bone", sub=1, rough=.05, rnd=.8)  # skulls on the arms
        b.box((.065, .05, .045), (x, -.21, .49), mat="bone", taper=(1.2, 1), rnd=.5)
        for e in (-1, 1): b.rock((.03, .02, .034), (x+e*.024, -.213, .528), mat="coal", sub=1, rough=0)
        b.box((.12, .15, .66), (s*.29, .33, .48), mat="stone_dark", bevel=.014, rnd=.35)
        b.box((.145, .175, .04), (s*.29, .33, .8), mat="gold", bevel=.008)
        b.cyl(.075, .13, (s*.29, .33, .88), (0, 0, 45), "stone_dark", r2=0, n=4, rnd=.7)
    back = [(-.24, .3), (-.24, .78), (-.12, .88), (0, .98), (.12, .88), (.24, .78), (.24, .3)]
    b.prism(back, .11, (0, .33, 0), mat="stone", bevel=.014, rnd=.5)
    inner = [(-.17, .38), (-.17, .75), (0, .89), (.17, .75), (.17, .38)]
    b.prism([(x*1.13, z+(.02 if z > .5 else -.02)) for x, z in inner], .14, (0, .33, 0), mat="gold", rnd=.4)
    b.prism(inner, .155, (0, .33, 0), mat="cloth_red", rnd=.4)
    b.prism([(0, .6), (-.06, .69), (0, .78), (.06, .69)], .175, (0, .33, 0), mat="gold", rnd=.9)
    for s in (-1, 1):                                    # iron blades fanned behind the back
        for a, l in ((14, .23), (34, .2)):
            q = math.radians(a)
            b.prism([(-.028, 0), (-.02, l*.7), (0, l), (.02, l*.7), (.028, 0)], .03, (s*(.08+.11*(a > 20)), .335, .85-.09*(a > 20)), (0, s*a, 0), "iron")
    b.box((.26, .012, .082), (0, -.484, .047), mat="cloth_red", rnd=.3)
    b.warp(range(len(b.verts)), lambda v: (v.x, v.y, v.z if v.z < .5 else .5+(v.z-.5)*.87))

# ---- rugs: stacked flat layers, 0.004 apart
def flat(b, pts, z, mat, rnd=.5, rim=0):
    """Upward polygon at height z; rim > 0 adds sides reaching down that far."""
    if sum(p[0]*q[1]-q[0]*p[1] for p, q in zip(pts, pts[1:]+pts[:1])) < 0: pts = pts[::-1]
    n = len(pts); vs = [(x, y, z) for x, y in pts]; fs = [tuple(range(n))]
    if rim:
        vs += [(x, y, z-rim) for x, y in pts]; fs += [(i, i+n, (i+1) % n+n, (i+1) % n) for i in range(n)]
    b.mesh(vs, fs, mat=mat, rnd=rnd, lp_origin=(0, 0, 0))

def rect(w, h, cx=0, cy=0): return [(cx-w/2, cy-h/2), (cx+w/2, cy-h/2), (cx+w/2, cy+h/2), (cx-w/2, cy+h/2)]
def dia(w, h, cx=0, cy=0): return [(cx-w/2, cy), (cx, cy-h/2), (cx+w/2, cy), (cx, cy+h/2)]
def stepped(w, h, n, cx=0, cy=0):
    """Diamond with stair-step edges, as woven on a loom."""
    q = []
    for i in range(n): q += [(w/2*(n-i)/n, h/2*i/n), (w/2*(n-i)/n, h/2*(i+1)/n)]
    q2 = [(-x, y) for x, y in reversed(q)]
    up = q+q2; pts = up+[(-x, -y) for x, y in up]
    out = []
    for p in pts:
        p = (cx+p[0], cy+p[1])
        if not out or math.dist(p, out[-1]) > 1e-5: out.append(p)
    if math.dist(out[0], out[-1]) < 1e-5: out.pop()
    return out

@prop("Rug_Rect")
def rug_rect(b):
    L = (.004, .008, .012, .016, .02)
    for s in (-1, 1):                                    # fringe
        t = 12; pts = [(s*.9, -.49)]
        for i in range(t):
            y = -.49+.98*i/t; pts += [(s*.955, y+.004), (s*1.0, y+.018), (s*1.0, y+.062), (s*.955, y+.076)]
        flat(b, pts+[(s*.9, .49)], L[0]-.001, "cloth_neutral", .5)
    flat(b, rect(1.91, 1), L[1], "cloth_blue", .3, .008)
    for s in (-1, 1):                                    # border motif
        for i in range(13): flat(b, dia(.1, .075, -.84+i*.14, s*.435), L[2], "gold" if i % 2 else "cloth_neutral", .5)
        for i in range(5): flat(b, dia(.075, .1, s*.89, -.29+i*.145), L[2], "cloth_neutral" if i % 2 else "gold", .5)
    for q in (1, -1):                                    # gold frame, mitred around the field
        flat(b, [(q*x, q*y) for x, y in ((-.82, -.37), (.82, -.37), (.79, -.34), (-.79, -.34))], L[2], "gold", .4, .004)
        flat(b, [(q*x, q*y) for x, y in ((.82, -.37), (.82, .37), (.79, .34), (.79, -.34))], L[2], "gold", .4, .004)
    flat(b, rect(1.58, .68), L[2], "cloth_red", .35)
    for s in (-1, 1):
        for x, m in ((.725, "cloth_neutral"), (.65, "cloth_blue")):     # zigzag bands
            n = 6; h = .66/n; z = [(s*(x+(.02 if i % 2 else -.02)), -.33+i*h) for i in range(n+1)]
            flat(b, z+[(px+.03, py) for px, py in reversed(z)], L[3], m, .6)
        flat(b, stepped(.3, .42, 4, s*.44), L[3], "gold", .3)
        flat(b, stepped(.17, .24, 3, s*.44), L[4], "cloth_blue", .5)
        for y in (-.24, .24): flat(b, stepped(.12, .14, 2, s*.235, y), L[3], "cloth_neutral", .5)
    flat(b, stepped(.56, .6, 5), L[3], "cloth_neutral", .2)
    for q in (1, -1):                                    # blue ring in two halves around a gold centre
        half = [(q*x, q*y) for x, y in stepped(.4, .42, 4) if y > -1e-6]
        flat(b, half+[(-q*.1, 0), (0, q*.11), (q*.1, 0)], L[4], "cloth_blue", .3)
    flat(b, dia(.2, .22), L[4], "gold", .6)

@prop("Rug_Round")
def rug_round(b):
    N = 24
    ring = []                                            # fringe
    for i in range(N):
        a = 2*math.pi*i/N; w = math.pi/N
        for r, d in ((.46, -w), (.5, -w*.45), (.5, 0), (.5, w*.45)): ring.append((r*math.cos(a+d), r*math.sin(a+d)))
    flat(b, ring, .003, "cloth_neutral", .5)
    flat(b, ngon(.468, N), .008, "cloth_blue", .3, .008)
    P = lambda r, a: (r*math.cos(a), r*math.sin(a))
    for i in range(16):                                  # border diamonds
        a = 2*math.pi*i/16
        flat(b, [P(.375, a), P(.412, a-.09), P(.45, a), P(.412, a+.09)], .012, "cloth_neutral" if i % 2 else "gold", .5)
    flat(b, ngon(.36, N), .012, "gold", .4, .004)
    flat(b, ngon(.335, N), .016, "cloth_red", .35)
    for i in range(8):                                   # star over the field, small lozenges between
        a = 2*math.pi*i/8
        flat(b, [P(.13, a), P(.2, a-.24), P(.3, a), P(.2, a+.24)], .02, "cloth_blue" if i % 2 else "cloth_neutral", .5)
    flat(b, [P(.125 if i % 2 == 0 else .085, 2*math.pi*(i+1)/16) for i in range(16)], .02, "gold", .5)
