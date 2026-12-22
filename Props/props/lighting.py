"""Lighting props. Flames are engine effects: each prop marks the spot with a Flame empty."""
import math
from mathutils import Vector, Matrix, Euler
from kit import prop

def aim(p0, p1):
    """Center, length and rotation that lay a Z-aligned part from p0 to p1."""
    p0, p1 = Vector(p0), Vector(p1); d = p1 - p0
    return (p0+p1)/2, d.length, [math.degrees(a) for a in d.to_track_quat("Z", "Y").to_euler()]

def strut(b, p0, p1, w, d, **k):
    c, l, r = aim(p0, p1); return b.box((w, d, l), c, r, **k)

def pole(b, p0, p1, r, r2=None, **k):
    c, l, rot = aim(p0, p1); return b.cyl(r, l, c, rot, r2=r2, **k)

def place(b, start, loc=(0,0,0), rot=(0,0,0)):
    """Moves everything added since vertex `start` as one group."""
    M = Matrix.Translation(loc) @ Euler([math.radians(a) for a in rot]).to_matrix().to_4x4()
    b.warp(range(start, len(b.verts)), lambda v: M @ v)

def polar(r, deg, z=0): return (r*math.cos(math.radians(deg)), r*math.sin(math.radians(deg)), z)

def candle(b, x, y, z, r, h, n=6, wick=.03, plain=False):
    """Melted-top candle standing at z. Returns the wick's tip."""
    b.lathe([(r*1.08, z), (r, z+h), (0, z+h-.004)] if plain else [(r*1.12, z), (r, z+h*.3), (r*1.06, z+h), (r*.6, z+h-.006), (0, z+h-.008)], (x, y, 0), mat="wax", n=n)
    b.box((.018, .018, wick+.01), (x, y, z+h+wick/2-.01), (0, 8, 20), mat="coal", skip="-z", rnd=0)
    return (x, y, z+h+wick)

def coals(b, spots, size, z, hot=.5):
    for i, (x, y, dz) in enumerate(spots):
        s = size*b.rng.uniform(.85, 1.15)
        b.rock((s, s, s*.8), (x, y, z+dz), (0, 0, b.rng.uniform(0, 360)), mat="ember" if b.rng.random() < hot else "coal", rough=.2)

@prop("Torch_Wall")
def torch_wall(b):
    b.prism([(-.085, .04), (0, -.003), (.085, .04), (.085, .3), (0, .36), (-.085, .3)], .03, (0, -.015, 0), mat="iron", rnd=.2, bevel=.006)
    for z in (.065, .27): b.cyl(.017, .02, (0, -.036, z), (90, 0, 0), mat="iron", n=6, r2=.011, rnd=.9, skip="-z")
    axis = Vector((0, -math.sin(math.radians(24)), math.cos(math.radians(24)))); foot = Vector((0, -.09, .06))
    at = lambda t: foot + axis*t
    b.tube([(0, -.02, .05), (0, -.075, .035), at(.02)], .018, n=5, rnd=.4)      # lower hook
    b.tube([(0, -.02, .22), at(.2)], .018, n=5, rnd=.4)                         # upper arm
    for t, r in ((.03, .04), (.2, .046)): b.cyl(r, .04, at(t), (24, 0, 0), mat="iron", n=8, rnd=.7)
    pole(b, at(0), at(.42), .026, .036, mat="wood", n=7)
    b.lathe([(0, .36), (.048, .36), (.095, .435), (.095, .465), (.072, .465), (0, .45)], foot, (24, 0, 0), mat="iron", n=8, rnd=.5)
    b.rock((.14, .14, .15), at(.515), (24, 0, 0), mat="coal", rough=.15)
    for a in (45, 135, 225, 315):
        s = len(b.verts)
        strut(b, polar(.083, a, .45), polar(.092, a, .585), .03, .03, mat="iron", taper=(.6, .6), rnd=.6, skip="-z")
        place(b, s, foot, (24, 0, 0))
    s = len(b.verts); coals(b, [polar(.055, a, 0) for a in (0, 90, 180, 270)], .065, .475, 1); place(b, s, foot, (24, 0, 0))
    b.empty("Flame", at(.58))

@prop("Torch_Standing")
def torch_standing(b):
    for a in (90, 210, 330):
        strut(b, polar(.125, a, .006), polar(.03, a+15, .98), .036, .036, mat="wood_dark", taper=(.85, .85))
        b.box((.05, .05, .035), polar(.122, a, .0175), (0, 0, a), mat="iron", taper=(.8, .8), rnd=.4)
        strut(b, polar(.085, a, .4), polar(.085, a+120, .4), .026, .03, mat="wood")
    b.cyl(.058, .05, (0, 0, .84), mat="rope", n=8, bevel=.01)
    b.lathe([(0, .93), (.06, .94), (.135, 1.03), (.15, 1.03), (.15, 1.075), (.12, 1.075), (0, 1.05)], mat="iron", n=12, rnd=.5)
    for a in (45, 135, 225, 315):
        strut(b, polar(.128, a, 1.05), polar(.135, a, 1.16), .03, .03, mat="iron", taper=(.5, .5), rnd=.8, skip="-z")
    b.rock((.15, .15, .15), (0, 0, 1.125), mat="coal", rough=.2)
    coals(b, [polar(.082, a, 0) for a in (0, 90, 180, 270)], .085, 1.09, 1)
    b.empty("Flame", (0, 0, 1.19))

@prop("Brazier")
def brazier(b):
    b.lathe([(0, .33), (.11, .345), (.2, .44), (.225, .535), (.25, .535), (.25, .59), (.205, .59), (.19, .55), (0, .55)], mat="iron", n=12, rnd=.45)
    for a in (45, 135, 225, 315):
        strut(b, polar(.232, a, .52), polar(.14, a, .22), .035, .035, mat="iron", rnd=.15)
        strut(b, polar(.14, a, .24), polar(.215, a, .012), .04, .035, mat="iron", rnd=.2)
        b.box((.06, .06, .03), polar(.215, a, .015), (0, 0, a), mat="iron", taper=(.75, .75), rnd=.6, skip="-z")
    b.torus(.145, .017, (0, 0, .225), n=8, m=3, rnd=.8)
    coals(b, [polar(.135, a, 0) for a in range(0, 360, 60)], .13, .585, .45)
    b.rock((.17, .17, .14), (0, 0, .63), mat="ember")
    b.empty("Flame", (0, 0, .7))

@prop("Candles")
def candles(b):
    pool = b.lathe([(.098, 0), (.09, .014), (.06, .022), (0, .024)], mat="wax", n=12, rnd=.1)
    b.warp(pool, lambda v: (v.x*(1+.12*math.sin(3*math.atan2(v.y, v.x)))*.9, v.y*(1+.1*math.cos(2*math.atan2(v.y, v.x)))*.9, v.z))
    tip = None
    for x, y, r, h, drips in ((.012, .038, .04, .19, (200, 320, 80)), (-.048, -.028, .036, .125, (150, 280)), (.044, -.038, .038, .08, (250, 10))):
        t = candle(b, x, y, .012, r, h, n=8, wick=.026); tip = tip or t
        for a in drips:
            l = h*b.rng.uniform(.35, .6); top = .012+h
            at = lambda k, z: (x+polar(r*k, a)[0], y+polar(r*k, a)[1], z)
            b.tube([at(.93, top-.004), at(.93, top-l*.45), at(.93, top-l*.8), at(.95, top-l)], (.008, .009, .012, 0), n=5, mat="wax", rnd=.9)
    b.empty("Flame", tip)

@prop("Candelabra")
def candelabra(b):
    b.lathe([(.085, 0), (.085, .025), (.035, .05), (.018, .08), (.018, .17), (.034, .195), (.018, .22), (.036, .385), (.02, .41), (.02, .44)], mat="gold", n=8, rnd=.4)
    cups = [(0, 0, .44)] + [polar(.115, a, .36) for a in (0, 90, 180, 270)]
    for x, y, z in cups[1:]:
        b.tube([(x*.1, y*.1, .3), (x*.55, y*.55, .255), (x*.98, y*.98, .29), (x, y, z)], .014, n=4, mat="gold", rnd=.6, caps=False)
    for i, (x, y, z) in enumerate(cups):
        b.lathe([(0, -.014), (.034, .008), (.034, .018), (0, .016)], (x, y, z), mat="gold", n=6, rnd=.85)
        t = candle(b, x, y, z+.012, .02, .1 if i == 0 else .075, n=5, wick=.024, plain=True)
        if i == 0: b.empty("Flame", t)

def chain(b, p0, p1, links, w=.034, r=.0135):
    """Interlocked oval links, alternately turned a quarter."""
    p0, p1 = Vector(p0), Vector(p1); d = p1-p0; pitch = d.length/links; half = pitch/2 + r*1.6
    q = d.to_track_quat("X", "Z")
    for i in range(links):
        idx = b.torus(1, 0.3, n=6, m=3, rnd=.3+.5*(i % 2)); c = p0 + d*((i+.5)/links); turn = Matrix.Rotation(math.pi/2*(i % 2), 3, "X")
        def fn(v):
            rad = math.hypot(v.x, v.y); ux, uy = v.x/rad, v.y/rad; off = (rad-1)/.3*r
            p = Vector((ux*(half-r+off), uy*(w-r+off), v.z/.3*r)); return c + q @ (turn @ p)
        b.warp(idx, fn)

@prop("Chandelier")
def chandelier(b):
    z = -.86
    b.lathe([(.385, z-.04), (.455, z-.04), (.455, z+.04), (.385, z+.04), (.385, z-.04)], mat="wood_dark", n=16, rnd=.5)
    for a in (0, 90): b.box((.8, .07, .05), (0, 0, z+(.004 if a else 0)), (0, 0, a), mat="wood", skip="-x +x")
    b.cyl(.085, .1, (0, 0, z), mat="iron", n=8, bevel=.015, rnd=.4)
    for i in range(8):
        a = i*45 + 22.5; x, y, _ = polar(.42, a)
        b.box((.095, .05, .1), (x, y, z), (0, 0, a), mat="iron", rnd=.35)
        b.lathe([(0, 0), (.05, .02), (.054, .04), (0, .035)], (x, y, z+.045), mat="iron", n=6, rnd=.75)
        candle(b, x, y, z+.078, .03, b.rng.uniform(.09, .15), n=6, plain=True)
    for a in (0, 90, 180, 270):
        x, y, _ = polar(.42, a)
        b.box((.1, .075, .1), (x, y, z), (0, 0, a), mat="iron", rnd=.6)
        chain(b, polar(.42, a, z+.05), polar(.045, a, -.2), 4, w=.042, r=.015)
    b.torus(.05, .017, (0, 0, -.2), n=10, m=4, rnd=.8)
    b.cyl(.035, .16, (0, 0, -.12), mat="iron", n=6, rnd=.4)
    b.cyl(.075, .045, (0, 0, -.0225), mat="iron", n=8, r2=.09, rnd=.6)
    b.empty("Flame", (0, 0, z+.22))

@prop("Lantern")
def lantern(b):
    b.box((.15, .15, .028), (0, 0, .014), mat="iron", bevel=.006, rnd=.35)
    for x in (-1, 1):
        for y in (-1, 1): b.box((.025, .025, .15), (x*.055, y*.055, .1), mat="iron", rnd=.5, skip="-z +z")
    for s in (-1, 1):   # a mid bar on each face
        b.box((.09, .016, .02), (0, s*.057, .1), mat="iron", rnd=.7, skip="-x +x"); b.box((.016, .09, .02), (s*.057, 0, .1), mat="iron", rnd=.7, skip="-y +y")
    b.box((.142, .142, .024), (0, 0, .182), mat="iron", rnd=.35)
    b.box((.128, .128, .045), (0, 0, .214), mat="iron", taper=(.35, .35), rnd=.75, skip="-z")
    b.cyl(.024, .025, (0, 0, .243), mat="iron", n=6, rnd=.4)
    b.torus(.024, .0105, (0, 0, .2655), (90, 0, 0), n=8, m=4, rnd=.9)
    candle(b, 0, 0, .026, .032, .05, n=8, wick=.02)
    b.empty("Flame", (0, 0, .115))

@prop("Campfire")
def campfire(b):
    b.lathe([(.4, 0), (.34, .025), (0, .045)], mat="dirt", n=12, rnd=.1)
    b.rock((.46, .46, .09), (0, 0, .055), mat="coal", rough=.3)
    for i in range(11):
        a = i*360/11 + b.rng.uniform(-3, 3); s = b.rng.uniform(.19, .23)
        h = s*b.rng.uniform(.68, .85)
        b.rock((s*.88, s*1.12, h), polar(.39, a, h/2), (0, 0, a), mat="stone" if i % 3 else "stone_dark", sub=2, rough=.16, flat_base=True)
    for i in range(5):
        a = i*72 + 12 + b.rng.uniform(-8, 8); p0, p1 = Vector(polar(.27, a, .075)), Vector(polar(-.055, a+14, .245)); d = (p1-p0).normalized()
        pole(b, p0, p1, .048, .04, mat="bark", n=7)
        pole(b, p0-d*.006, p0+d*.02, .038, mat="wood_light", n=7)
        pole(b, p1-d*.09, p1+d*.006, .043, .036, mat="coal", n=7)
    coals(b, [polar(b.rng.uniform(.1, .24), a+48, 0) for a in range(0, 360, 36)], .085, .1, .8)
    b.empty("Flame", (0, 0, .2))
