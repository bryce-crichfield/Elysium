"""Gameplay props: cover, portal, banners, markers and town practice gear."""
import math
from mathutils import Vector
from kit import prop
from props.lighting import candle, place, polar, pole, strut

# Banner_Stand and Banner_Stand_Cloth are separate models placed at one origin: both read these.
BAR_Y, BAR_Z, BAR_R, BAR_HALF, POLE_R = -.058, 1.78, .022, .3, .03

def bag(b, size, loc, yaw=0, n=6, caps=True):
    """Slumped pillow of a sack along X, pinched to a flat sewn seam at both ends."""
    #        along, width, height
    prof = [(-.5, .84, .15), (-.43, .78, .2), (-.33, .98, .82), (0, 1, 1), (.33, .98, .82), (.43, .78, .2), (.5, .84, .15)]
    s = len(b.verts); idx = b.lathe([(0, -.5)]*caps + [(1, t) for t, _, _ in prof] + [(0, .5)]*caps, mat="burlap", n=n)
    ph = b.rng.uniform(0, 6); sq = lambda t: math.copysign(abs(t)**.75, t)
    dims = [(0, 0)]*caps + [p[1:] for p in prof for _ in range(n)] + [(0, 0)]*caps
    for k, v in enumerate(idx):
        w, h = dims[k]; c = b.verts[v].copy(); t = c.z
        slump = -.8*t*t*(1-.3*h) + .03*math.sin(7*t+ph)*(abs(t) < .4)      # ends droop
        z = sq(c.y/.866)*h/2 + slump
        b.verts[v] = Vector((t*size[0], sq(c.x)*w*size[1]/2, max(-.5, z)*size[2]))
    place(b, s, loc, (0, 0, yaw))

@prop("Cover_Low", sharp=62)
def cover_low(b):
    h, pitch = .168, .144
    rows = [((-.1, .1), .197), ((-.088, .088), .2), ((0,), .27), ((0,), .23)]
    b.box((.84, .1, .46), (0, 0, .27), mat="burlap", rnd=0)     # blocks light between bags
    for k, (ys, d) in enumerate(rows):
        for m, y in enumerate(ys):
            c = (-.05, .06)[(k+m) % 2]      # staggers the joints course by course
            for i, (x0, x1) in enumerate(((-.5, c-.12), (c-.2, c+.2), (c+.12, .5))):
                bag(b, (x1-x0, d, h), ((x0+x1)/2, y, h/2 + k*pitch), 0 if i != 1 else b.rng.uniform(-3, 3), caps=i != 1)   # middle ends are buried

def crate(b, size, loc, yaw=0, brace=True):
    """Plank box inside a proud timber frame; braces on front and back."""
    sx, sy, sz = size; t = .055; s = len(b.verts)
    b.box((sx-.03, sy-.03, sz-.02), (0, 0, sz/2), mat="wood", rnd=.25)
    for n in range(3):   # lid boards
        w = (sx-.02)/3; b.box((w-.012, sy-.02, .03), ((n-1)*w, 0, sz-.013), mat="wood_light", rnd=.2+.3*n, skip="-z")
    for x in (-1, 1):
        for y in (-1, 1): b.box((t, t, sz-.004), (x*(sx-t)/2, y*(sy-t)/2, sz/2-.002), mat="wood_dark")
    for z in (t/2, sz-t/2-.012):
        for y in (-1, 1): b.box((sx-2*t+.01, .03, t), (0, y*(sy-.036)/2, z), mat="wood_dark", skip="-x +x")
        for x in (-1, 1): b.box((.03, sy-2*t+.01, t), (x*(sx-.036)/2, 0, z), mat="wood_dark", skip="-y +y")
    if brace:
        d = 1 if b.rng.random() < .5 else -1
        for y in (-1, 1): strut(b, (-d*(sx/2-t), y*(sy/2-.02), t), (d*(sx/2-t), y*(sy/2-.02), sz-t), .024, .05, mat="wood_dark")
    place(b, s, loc, (0, 0, yaw))

@prop("Cover_High")
def cover_high(b):
    for i, h in enumerate((1.22, 1.38, 1.3, 1.4, 1.26, 1.33)):   # palisade behind the crates
        w = 1/6; x = -.5 + w*(i+.5); c = b.rng.uniform(.02, .05)*(1 if i % 2 else -1)
        b.prism([(-w/2+.004, 0), (w/2-.004, 0), (w/2-.004, h-max(c, 0)), (-w/2+.004, h+min(c, 0))], .045, (x, .2, 0), mat="wood", rnd=.15*i+.1)
    for z in (.4, 1.05): b.box((.96, .03, .09), (0, .235, z), (0, 1.5 if z > 1 else -1, 0), mat="wood_dark")
    crate(b, (.54, .4, .56), (-.225, -.045, 0))
    crate(b, (.42, .38, .46), (.28, -.05, 0), 2)
    crate(b, (.44, .36, .42), (-.2, -.02, .558), -4)
    crate(b, (.38, .34, .36), (.27, -.015, .458), 5)
    crate(b, (.3, .28, .26), (-.19, .0, .975), 7, brace=False)
    bag(b, (.34, .24, .15), (.27, -.02, .885), 12)

@prop("Portal_Frame", sharp=35)
def portal_frame(b):
    cz, n = 1.25, 14
    core = b.lathe([(.625, -.125), (.83, -.125), (.83, .125), (.625, .125), (.625, -.125)], mat="stone_dark", n=28, rnd=.3)
    b.warp(core, lambda v: (v.x, -v.z, v.y + cz))
    for i in range(n):
        a = math.radians(90 + 360*i/n); h = math.pi/n - .012; key = i == 0
        r0, r1 = .605, (1.02 if key else .87 + b.rng.uniform(-.015, .015)); d = .38 if key else .3 + b.rng.uniform(-.012, .012)
        P = lambda r, t: (r*math.cos(t), cz + r*math.sin(t))
        b.prism([P(r0, a-h), P(r1, a-h), P(r1, a+h), P(r0, a+h)], d, mat="stone", bevel=.018)
        if i % 2 == 0 and i != n//2:   # glowing glyphs on both faces of alternate stones
            x, z = P(.74, a); roll = 90 - math.degrees(a)
            for s in (-1, 1): b.box((.07, .02, .07), (x, s*(d/2+.002), z), (0, roll+45, 0), mat="rune", rnd=.8, skip="+y" if s < 0 else "-y")
    b.box((.2, .26, .24), (0, 0, 2.38), mat="stone_light", taper=(.3, .3), bevel=.012)
    b.box((1.8, .4, .16), (0, 0, .08), mat="stone_dark", bevel=.02)
    b.box((1.42, .36, .27), (0, 0, .275), mat="stone", bevel=.02)
    b.box((1.04, .27, .2), (0, 0, .46), mat="stone_dark", rnd=.6)      # bedding under the ring
    for s in (-1, 1):   # shoulders cradling the ring
        b.box((.32, .34, .52), (s*.65, 0, .55), mat="stone", taper=(.8, .9), bevel=.02)
        b.box((.2, .34, .24), (s*.79, 0, .27), mat="stone_light", taper=(.75, .85), bevel=.015)

@prop("Banner_Stand")
def banner_stand(b):
    b.cyl(.075, .09, (0, 0, .085), mat="iron", n=8, r2=.05, rnd=.6)
    for a in (0, 90):
        b.box((.3, .06, .055), (0, 0, .0275 + (.003 if a else 0)), (0, 0, a), mat="wood_dark", taper=(.9, .8))
    b.cyl(POLE_R, 1.84, (0, 0, .93), mat="wood", n=8, r2=.025, skip="-z")
    for z in (.45, 1.1): b.cyl(.037, .035, (0, 0, z), mat="iron", n=8, rnd=.5)
    b.cyl(BAR_R, 2*BAR_HALF-.07, (0, BAR_Y, BAR_Z), (0, 90, 0), mat="wood_dark", n=8, skip="-z +z")
    for s in (-1, 1): b.lathe([(0, -.022), (.03, -.012), (.03, .008), (0, .035)], (s*(BAR_HALF-.035), BAR_Y, BAR_Z), (0, s*90, 0), mat="gold", n=8, rnd=.5)
    b.box((.07, .1, .075), (0, -.03, BAR_Z), mat="iron", rnd=.4)
    b.lathe([(0, 1.83), (.04, 1.85), (.022, 1.875), (.045, 1.91), (0, 2.0)], mat="gold", n=8, rnd=.7)

@prop("Banner_Stand_Cloth", sharp=50)
def banner_stand_cloth(b):
    w, t, z0, nx, nz = .46, .012, BAR_Z, 6, 6; sleeve = BAR_R + .012
    def sheet(width, top, bottom, notch, y, thick, rnd, tip=0):
        """Closed, gently rippled panel. notch lifts the middle of the bottom edge (swallowtail)."""
        vs = []
        for side in (-1, 1):
            for j in range(nz+1):
                for i in range(nx+1):
                    u = i/nx*2-1; f = j/nz; low = bottom + notch*(1-abs(u)); z = top + (low-top)*f
                    drop = (BAR_Z-z); x = u*width/2
                    vs.append((x, y + side*thick/2 + (.006 + .03*max(0, drop-.65))*math.sin(x*16+1)*min(1, drop*2), z))
        N = (nx+1)*(nz+1); at = lambda s, i, j: s*N + j*(nx+1) + i; fs = []
        for j in range(nz):
            for i in range(nx):
                fs.append((at(0,i,j+1), at(0,i+1,j+1), at(0,i+1,j), at(0,i,j)))
                fs.append((at(1,i,j), at(1,i+1,j), at(1,i+1,j+1), at(1,i,j+1)))
        for i in range(nx): fs += [(at(0,i,0), at(0,i+1,0), at(1,i+1,0), at(1,i,0)), (at(1,i,nz), at(1,i+1,nz), at(0,i+1,nz), at(0,i,nz))]
        for j in range(nz): fs += [(at(1,0,j), at(1,0,j+1), at(0,0,j+1), at(0,0,j)), (at(0,nx,j), at(0,nx,j+1), at(1,nx,j+1), at(1,nx,j))]
        b.mesh(vs, fs, mat="cloth_neutral", rnd=rnd)
    y = BAR_Y - sleeve + t/2 + .002
    sheet(w, z0, .62, .2, y, t, .55)
    for s in (-1, 1):   # the sleeve leaves the middle open for the pole's bracket
        l = w/2-.045; b.cyl(sleeve, l, (s*(w/2-l/2), BAR_Y, BAR_Z), (0, 90, 0), mat="cloth_neutral", n=8, rnd=.95)
    for r, rn, dy in ((.13, .0, .012), (.07, 1, .017)):   # diamond emblem
        b.prism([(0, -r*1.3), (r, 0), (0, r*1.3), (-r, 0)], .02, (0, y-dy, 1.32), mat="cloth_neutral", rnd=rn, skip="+y")

@prop("Spawn_Marker")
def spawn_marker(b):
    n = 20
    b.lathe([(.5, 0), (.5, .014), (.485, .022), (0, .022)], mat="stone_dark", n=n, rnd=.5)
    def ring(r, w, top, mat, n, rot=0, rnd=.5):
        b.lathe([(r, .015), (r, top), (r-w, top), (r-w, .015)], (0, 0, 0), (0, 0, rot), mat=mat, n=n, rnd=rnd)
    ring(.47, .055, .036, "stone_light", n); ring(.2, .035, .031, "rune", 14, rnd=.4)
    for i in range(7):   # seven separate rays with a glyph in each gap
        a = 90 + i*360/7
        b.prism([(.185, 0), (.26, .06), (.405, 0), (.26, -.06)], .024, (0, 0, .025), (90, 0, a), mat="stone_light", rnd=.8, skip="-y")
        b.box((.085, .028, .018), polar(.335, a+180/7, .023), (0, 0, a+180/7+(35 if i % 2 else -35)), mat="rune", rnd=.9, skip="-z")
    b.cyl(.075, .024, (0, 0, .025), mat="rune", n=6, r2=.06, rnd=.8, skip="-z")

@prop("Altar")
def altar(b):
    b.box((1, .9, .1), (0, 0, .05), mat="stone_dark", bevel=.015)
    b.box((.86, .7, .09), (0, .02, .14), mat="stone", bevel=.015)
    b.box((.56, .34, .42), (0, .03, .38), mat="stone", skip="-z +z")
    for x in (-1, 1):
        for y in (-1, 1):
            b.box((.13, .13, .07), (x*.27, .03+y*.16, .21), mat="stone_light", bevel=.01)
            b.cyl(.048, .32, (x*.27, .03+y*.16, .4), mat="stone_light", n=8, skip="-z +z")
            b.box((.12, .12, .05), (x*.27, .03+y*.16, .565), mat="stone_light", bevel=.01)
    b.box((.84, .56, .09), (0, .02, .63), mat="stone", bevel=.018, rnd=.8)
    for s in (-1, 1): b.box((.035, .02, .17), (s*.12, -.145, .37), (0, 0, 0), mat="rune", rnd=.8)
    b.box((.09, .02, .09), (0, -.145, .37), (0, 45, 0), mat="rune", rnd=.8)
    b.box((.24, .575, .012), (0, .02, .678), mat="cloth_red", rnd=.6)            # runner over the slab
    for s in (-1, 1):
        l = .17 if s < 0 else .24
        b.prism([(-.12, 0), (.12, 0), (.12, -l), (0, -l-.05), (-.12, -l)], .014, (0, .02+s*.287, .684), mat="cloth_red", rnd=.45)
        b.box((.244, .02, .02), (0, .02+s*.288, .684-l+.01), mat="gold", rnd=.5)
    b.lathe([(.05, .68), (.022, .7), (.025, .715), (.085, .75), (.09, .775), (.07, .775), (0, .74)], (0, .03, 0), mat="gold", n=10, rnd=.6)
    b.rock((.1, .1, .06), (0, .03, .765), mat="rune", rnd=.9)
    for x, y, r, h in ((-.32, .12, .035, .1), (-.27, .03, .03, .06), (.32, .1, .035, .08), (.29, -.08, .03, .055), (.35, .0, .028, .045)):
        candle(b, x, y, .67, r, h, n=7, wick=.02)

def sword(b, loc, rot, l=.62, gem="cloth_red"):
    """Point down at loc; hilt up."""
    s = len(b.verts); w = .05
    blade = b.lathe([(0, 0), (w, .09), (w*1.05, l)], mat="iron", n=4, rnd=1)
    b.warp(blade, lambda v: (v.x, v.y*.36, v.z))
    b.box((.2, .05, .045), (0, 0, l+.01), mat="gold", taper=(.9, .9), rnd=.4)
    b.cyl(.021, .15, (0, 0, l+.1), mat="leather", n=6, skip="-z +z"); b.rock((.062, .055, .062), (0, 0, l+.19), mat="gold", rough=.05, rnd=.8)
    place(b, s, loc, rot)

def spear(b, loc, rot, l=1.19):
    s = len(b.verts)
    b.cyl(.021, l-.2, (0, 0, (l-.2)/2), mat="wood_light", n=6)
    b.cyl(.032, .06, (0, 0, l-.24), mat="cloth_red", n=6, r2=.028)
    head = b.lathe([(.022, l-.22), (.062, l-.15), (0, l)], mat="iron", n=4, rnd=1); b.warp(head, lambda v: (v.x, v.y*.4, v.z))
    place(b, s, loc, rot)

@prop("Weapon_Rack")
def weapon_rack(b):
    for s in (-1, 1):
        b.box((.075, .4, .07), (s*.45, 0, .035), mat="wood_dark", taper=(.9, .92), bevel=.008)
        b.box((.07, .07, .86), (s*.45, .07, .48), mat="wood", bevel=.008)
        strut(b, (s*.45, -.13, .06), (s*.45, .06, .42), .045, .045, mat="wood_dark")
        b.box((.09, .09, .035), (s*.45, .07, .915), mat="iron", taper=(.6, .6), rnd=.5)
    b.box((.86, .05, .08), (0, .085, .74), mat="wood", bevel=.008)      # upper rail
    b.box((.86, .05, .07), (0, .085, .36), mat="wood")
    b.box((.86, .17, .045), (0, -.03, .1), mat="wood", bevel=.008)      # weapon tray
    b.box((.86, .03, .09), (0, -.115, .115), mat="wood_dark")
    xs = (-.36, -.19, 0, .19, .36)
    for i in range(6):   # pegs between the weapons
        x = (-.42, -.275, -.095, .095, .275, .42)[i]
        b.box((.03, .11, .03), (x, .015, .75), (-12, 0, 0), mat="wood_dark", skip="+y")
    for i, x in enumerate(xs):
        lean = -5 + b.rng.uniform(-.8, .8); roll = b.rng.uniform(-1.5, 1.5)
        if i in (0, 4): spear(b, (x, -.045, .112), (lean, roll, 0), 1.09)
        else: sword(b, (x, -.045, .112), (lean, roll, 0), .7 if i == 2 else .62)

@prop("Training_Dummy", sharp=45)
def training_dummy(b):
    for a in (0, 90): b.box((.4, .075, .06), (0, 0, .03 + (.004 if a else 0)), (0, 0, a), mat="wood_dark", taper=(.92, .8))
    for a in (45, 225): strut(b, polar(.15, a-45, .05), polar(.02, a-45, .27), .04, .04, mat="wood_dark")
    b.cyl(.04, .7, (0, 0, .35), mat="wood", n=7, skip="-z +z")
    b.cyl(.033, .72, (0, 0, 1.09), (0, 90, 2), mat="wood", n=5)                      # arms
    torso = b.lathe([(0, .6), (.12, .62), (.165, .75), (.15, .9), (.185, 1.08), (.12, 1.19), (0, 1.21)], mat="burlap", n=9, rnd=.4)
    b.warp(torso, lambda v: (v.x, v.y*.8, v.z))
    for s in (-1, 1):
        b.lathe([(.075, 0), (.062, .13), (.0, .14)], (s*.15, 0, 1.09), (0, s*90, 0), mat="burlap", n=7, rnd=.7)
        b.lathe([(.045, 0), (.04, .03), (.085, .12), (0, .09)], (s*.28, 0, 1.09), (0, s*90, 0), mat="hay", n=7, rnd=.6)
    b.lathe([(.09, 1.17), (.13, 1.215), (0, 1.25)], mat="hay", n=8, rnd=.8)             # straw collar
    b.lathe([(0, 1.2), (.09, 1.24), (.118, 1.34), (.085, 1.45), (0, 1.5)], mat="burlap", n=8, rnd=.9)
    b.lathe([(.115, .56), (.075, .63), (0, .66)], mat="hay", n=6, rnd=.5)
    for z, r in ((.78, .172),): b.warp(b.torus(r, .016, (0, 0, z), mat="rope", n=9, m=3), lambda v: (v.x, v.y*.82, v.z))
    for r, y, m in ((.105, -.158, "cloth_red"), (.066, -.165, "cloth_neutral"), (.03, -.172, "cloth_red")):   # target
        b.cyl(r, .06, (0, y+.03, .97), (90, 0, 0), mat=m, n=8, skip="-z", rnd=.7)
