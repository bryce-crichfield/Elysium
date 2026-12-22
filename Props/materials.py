"""Procedural materials. Each returns an emission-only material (its color is the albedo) driven by
point attributes "lp" (part-local position, longest axis along X) and "rnd" (0..1 per part).
Patterns depend on lp and rnd only, so pieces that share both across a tile end stay seamless; "seam"
(position in the tile, 0 on props that do not tile) fades out what can't match at a tile border."""
import bpy

# name: (dark, light) linear-ish sRGB hex
NAMES = {
 "stone": ("6E7078","8E9098"), "stone_dark": ("555862","70737D"), "stone_light": ("9A9890","B8B5AA"),
 "mortar": ("5C5A58","6C6A66"), "cobble": ("74726E","969288"), "dirt": ("6B5440","86694E"),
 "wood": ("72543C","94704E"), "wood_dark": ("4E3524","6B4A30"), "wood_light": ("9C7C54","BC9A6C"),
 "plaster": ("B5A78C","CFC2A6"), "iron": ("50535A","70747C"), "gold": ("94743C","BC9A58"),
 "cloth_red": ("7C3230","984440"), "cloth_blue": ("344A6C","476286"), "cloth_green": ("3F6440","5A8455"),
 "cloth_neutral": ("B4AFA4","D0CABE"), "burlap": ("A08258","BFA075"), "leather": ("6B4228","8C5A38"),
 "clay": ("A35C38","C67A4E"), "ceramic": ("A9B0B0","CDD3D0"), "wax": ("D8CBA4","F0E6C4"),
 "coal": ("35302E","4C4440"), "ember": ("E0561C","FFB040"), "bone": ("BFB394","DDD2B4"),
 "paper": ("BDB08E","D4C8A8"), "leaf": ("5A6C38","728042"), "leaf_dark": ("465632","5A683A"),
 "bark": ("5E4632","7D6046"), "bark_dead": ("6C6258","8C8276"), "grass": ("626F38","828C48"),
 "hay": ("B8923C","DDBB60"), "rope": ("A08455","C4A874"), "glass_warm": ("E8A040","FFD880"),
 "water": ("2F5F70","4A8496"), "rune": ("4C8FB8","7CC4E0"),
}

def _rgb(h):
    c = [int(h[i:i+2], 16) / 255 for i in (0, 2, 4)]
    return tuple(x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in c) + (1,)

# ---- shader math: sockets with operators
class S:
    def __init__(self, g, sock): self.g, self.s = g, sock
    def __add__(self, o): return self.g.math("ADD", self, o)
    def __sub__(self, o): return self.g.math("SUBTRACT", self, o)
    def __mul__(self, o): return self.g.math("MULTIPLY", self, o)
    def __rsub__(self, o): return self.g.math("SUBTRACT", o, self)
    __radd__, __rmul__ = __add__, __mul__

class Graph:
    """Node tree builder. q is the pattern position: lp, shifted per part by rnd."""
    def __init__(self, tree):
        self.n, self.l = tree.nodes, tree.links; self.n.clear()
        self.rnd = S(self, self.node("Attribute", attribute_name="rnd").outputs["Fac"])
        lp = S(self, self.node("Attribute", attribute_name="lp").outputs["Vector"])
        self.q = self.vec("ADD", lp, self.xyz(self.rnd*37.1, self.rnd*23.7, self.rnd*51.3))
        sep = self.node("SeparateXYZ"); self.put(sep.inputs[0], self.q)
        self.x, self.y, self.z = (S(self, o) for o in sep.outputs)
        at = self.node("SeparateXYZ"); self.put(at.inputs[0], S(self, self.node("Attribute", attribute_name="seam").outputs["Vector"]))
        # distance from the tile's center toward its border (.5); 0 on props that don't tile
        self.rim = self.math("MAXIMUM", *(self.math("ABSOLUTE", S(self, o)) for o in at.outputs[:2]))
    def node(self, kind, **props):
        n = self.n.new("ShaderNode" + kind)
        for k, v in props.items(): setattr(n, k, v)
        return n
    def put(self, sock, v):
        if isinstance(v, S): self.l.new(v.s, sock)
        else: sock.default_value = v
    def math(self, op, *xs):
        n = self.node("Math", operation=op)
        for i, x in enumerate(xs): self.put(n.inputs[i], x)
        return S(self, n.outputs[0])
    def vec(self, op, a, b, out=0):
        n = self.node("VectorMath", operation=op); self.put(n.inputs[0], a); self.put(n.inputs[1], b)
        return S(self, n.outputs[out])
    def xyz(self, x, y, z):
        n = self.node("CombineXYZ")
        for i, v in enumerate((x, y, z)): self.put(n.inputs[i], v)
        return S(self, n.outputs[0])
    def step(self, lo, hi, x):
        """Smoothstep from 0 at lo to 1 at hi."""
        n = self.node("MapRange", interpolation_type="SMOOTHSTEP")
        self.put(n.inputs[0], x); self.put(n.inputs[1], lo); self.put(n.inputs[2], hi)
        return S(self, n.outputs[0])
    def mix(self, f, a, b, blend="MIX"):
        n = self.node("Mix", data_type="RGBA", blend_type=blend, clamp_factor=True)
        for k, v in zip((0, 6, 7), (f, a, b)): self.put(n.inputs[k], v)
        return S(self, n.outputs[2])
    def scaled(self, scale, p=None):
        return self.vec("MULTIPLY", p or self.q, scale if isinstance(scale, tuple) else (scale,)*3)
    def noise(self, scale, detail=1, p=None):
        """About .3 to .7; features are 1/scale units across."""
        n = self.node("TexNoise"); self.put(n.inputs["Vector"], self.scaled(scale, p))
        n.inputs["Scale"].default_value = 1; n.inputs["Detail"].default_value = detail
        return S(self, n.outputs[0])
    def warp(self, scale, amount):
        n = self.node("TexNoise"); self.put(n.inputs["Vector"], self.scaled(scale)); n.inputs["Scale"].default_value = 1
        n.inputs["Detail"].default_value = 0
        off = self.vec("SUBTRACT", S(self, n.outputs["Color"]), (.5, .5, .5))
        return self.vec("ADD", self.q, self.scaled(amount*2, off))
    def cells(self, scale, p=None, edge=False):
        """(distance, random 0..1 per cell); distance is to the cell border if edge."""
        n = self.node("TexVoronoi", feature="DISTANCE_TO_EDGE" if edge else "F1")
        self.put(n.inputs["Vector"], self.scaled(scale, p)); n.inputs["Scale"].default_value = 1
        if edge: return S(self, n.outputs["Distance"]), None
        c = self.node("SeparateColor"); self.l.new(n.outputs["Color"], c.inputs[0])
        return S(self, n.outputs["Distance"]), S(self, c.outputs[0])
    def wave(self, x, period): return self.math("SINE", x*(6.28318/period))*.5 + .5
    def contour(self, field, lines):
        """Thin lines along the level sets of a field."""
        return self.step(.6, .92, self.math("ABSOLUTE", self.math("FRACT", field*lines) - .5)*2)

# ---- patterns: each returns (tone 0..1 from dark to light, [(mask, hex or brightness factor), ...])
def wood(g):
    d, r = g.cells((2.4, 5, 5)); has = g.step(.54, .56, r)
    ring = (1 - g.step(.05, .55, d))*has
    grain = g.contour(g.noise((1.3, 7, 7)) + ring*.3, 9)
    tone = g.step(.42, .58, g.noise((1.8, 13, 13)))*.45 + g.noise((3, 38, 38))*.5 + .02
    return tone, [(grain*.6, .62), ((1 - g.step(.07, .2, d))*has*.8, .5)]

def rocky(g, crack=.7, chips=.5):
    p = g.warp(6, .07)
    tone = g.step(.42, .5, g.noise(5, 1, p))*.4 + g.step(.5, .6, g.noise(9, 1, p))*.35 + g.noise(22, 0)*.25
    d, r = g.cells(11, p); chip = (1 - g.step(.24, .32, d))*g.step(.72, .74, r)*chips
    pit = (1 - g.step(.2, .28, d))*(1 - g.step(.13, .15, r))*chips
    marks = [(chip, 1.3), (pit, .66)]
    if crack:
        e, _ = g.cells(2.6, p, edge=True)
        marks.append(((1 - g.step(.015, .045, e))*g.step(.5, .56, g.noise(2.7))*crack, .5))
    return tone, marks

def cobble(g): return rocky(g, 0, .7)

def mortar(g): return g.step(.4, .6, g.noise(12))*.5 + g.noise(34)*.5, []

def dirt(g):
    p = g.warp(8, .04); d, r = g.cells(13, p)
    inner = 1 - g.step(.36, .48, g.rim)     # flat at a tile's border, so any two tiles meet
    tone = g.step(.42, .56, g.noise(5, 2, p))*.6 + g.noise(26)*.4
    return (tone - .5)*inner + .5, [((1 - g.step(.22, .32, d))*g.step(.7, .72, r)*inner*.7, "9A8468"),
                                    ((1 - g.step(.25, .4, d))*(1 - g.step(.2, .22, r))*inner*.6, .68)]

def plaster(g):
    p = g.warp(4, .08)
    tone = g.step(.42, .52, g.noise((4, 9, 7), 1, p))*.45 + g.step(.45, .6, g.noise((8, 5, 5), 1, p))*.35 + .05
    e, _ = g.cells(1.7, g.warp(6, .08), edge=True)
    return tone, [(g.step(.5, .62, g.noise(3.2, 2))*.4, "A08A68"), ((1 - g.step(.01, .03, e))*g.step(.53, .58, g.noise(2.2))*.6, .6)]

def iron(g):
    d, r = g.cells(13, g.warp(7, .02))
    tone = (1 - g.step(.1, .55, d))*.65 + r*.45
    return tone, [(g.step(.59, .68, g.noise(7, 2))*.55, "7A5842")]

def gold(g):
    d, r = g.cells(14, g.warp(7, .02))
    return (1 - g.step(.1, .6, d))*.4 + r*.3 + g.noise(5)*.3, [(g.step(.55, .66, g.noise(6, 1))*.35, "7C5C34")]

def cloth(g):
    return g.step(.28, .72, g.noise((1, 5, 5), 0, g.warp(3, .03)))*.5 + .25, []

def burlap(g):      # no weave: planar threads cut through a round bag look like wood grain
    return g.step(.3, .7, g.noise(6, 1))*.45 + g.noise(45, 0)*.3 + .12, []

def leather(g):
    p = g.warp(7, .04); e, _ = g.cells(9, p, edge=True)
    return g.step(.4, .58, g.noise(5, 1, p))*.6 + g.noise(16)*.4, [((1 - g.step(.02, .08, e))*g.step(.45, .55, g.noise(4))*.5, .65), (g.step(.58, .68, g.noise(8))*.35, 1.4)]

def clay(g):
    band = g.wave(g.x + g.noise(5)*.05, .055)
    return band*.4 + g.step(.42, .55, g.noise(5, 1))*.4 + g.noise(16)*.2, [(g.step(.58, .66, g.noise(7))*.35, "D69468"), ((1 - g.step(.5, .54, g.noise(3) + .16))*.3, .7)]

def ceramic(g):
    d, r = g.cells(15)
    return g.step(.4, .6, g.noise(4, 1, g.warp(4, .06)))*.7 + .15, [((1 - g.step(.12, .2, d))*g.step(.72, .74, r)*.6, "7F8C94")]

def wax(g):
    drip = g.noise((3, 15, 15), 1, g.warp(6, .03))
    return g.step(.4, .58, drip)*.7 + g.noise(8)*.3, [(g.contour(drip, 4)*.3, .8)]

def coal(g):
    d, r = g.cells(16); e, _ = g.cells(16, edge=True)
    return r*.8 + .1, [((1 - g.step(.02, .1, e))*.35, 1.7), (g.step(.82, .84, r)*.5, "6A625E")]

def ember(g):
    h = g.noise(9, 1, g.warp(9, .04)); e, _ = g.cells(11, g.warp(10, .02), edge=True)
    return g.step(.42, .6, h), [(g.step(.58, .68, h)*.7, "FFE08A"), ((1 - g.step(.38, .47, h))*g.step(.06, .16, e)*.85, "7A2414")]

def bone(g):
    s = g.noise((2.5, 16, 16), 1)
    d, r = g.cells(13)
    return g.step(.38, .6, s)*.6 + g.noise(6)*.4, [(g.step(.55, .66, g.noise(5, 1))*.4, "A08C64"), (g.contour(s, 4)*.25, .7), ((1 - g.step(.15, .24, d))*(1 - g.step(.2, .22, r))*.5, .65)]

def paper(g):
    leaf = g.wave(g.z, .019)
    return leaf*.35 + g.step(.4, .58, g.noise(5))*.4 + .15, [((1 - g.step(.0, .35, leaf))*.4, .72), (g.step(.56, .68, g.noise(4, 2))*.35, "B89A68")]

def foliage(g):
    d, r = g.cells(13, g.warp(9, .03))
    return g.step(.42, .54, g.noise(4.5))*.35 + r*.4 + (1 - g.step(.1, .6, d))*.25, [(g.step(.8, .82, r)*(1 - g.step(.4, .5, d))*.7, 1.18), (g.step(.5, .7, d)*.4, .68)]

def bark(g):
    p = g.warp((3, 9, 9), .03); e, _ = g.cells((4.5, 17, 17), p, edge=True)
    return g.step(.04, .3, e)*.55 + g.noise((3, 30, 30))*.45, [((1 - g.step(.02, .12, e))*.75, .55), (g.step(.56, .64, g.noise((3, 10, 10)))*.4, 1.3)]

def grass(g):
    s = g.noise((2.5, 26, 26))
    return g.step(.4, .58, s)*.6 + g.noise(5)*.4, [(g.contour(s, 3)*.25, .75), (g.step(.6, .68, s)*.4, 1.15)]

def hay(g):
    a = g.noise((4, 30, 30), 1, g.warp(3, .06)); b = g.noise((26, 6, 26), 1, g.warp(4, .09))
    return g.step(.38, .62, a)*.7 + g.noise(5)*.3, [(g.contour(a, 3)*.5, .6), (g.step(.6, .66, b)*.6, "F0D88C"), ((1 - g.step(.34, .4, b))*.5, "94702C")]

def rope(g):
    w = g.wave(g.x + g.y + g.z, .05)
    return w*.7 + g.noise(20)*.3, [((1 - g.step(.0, .3, w))*.6, .58)]

def glass(g):
    h = g.noise(6, 1, g.warp(5, .06))
    return g.step(.38, .62, h)*.8 + .1, [(g.step(.57, .66, h)*.5, "FFF0B8")]

def water(g):
    h = g.noise((4, 7, 7), 1, g.warp(5, .1))
    return g.step(.38, .62, h), [(g.contour(h, 5)*g.step(.42, .56, g.noise(4))*.4, "8FC0C8")]

def rune(g):
    h = g.noise(8, 1, g.warp(7, .05))
    return g.step(.36, .64, h)*.8 + .1, [(g.step(.56, .7, h)*.4, "B8ECF8")]

# name: (pattern, edge wear strength)
LOOK = {
 "stone": (rocky, .6), "stone_dark": (rocky, .6), "stone_light": (rocky, .6), "mortar": (mortar, 0), "cobble": (cobble, .55),
 "dirt": (dirt, 0), "wood": (wood, .8), "wood_dark": (wood, .8), "wood_light": (wood, .7), "plaster": (plaster, .3),
 "iron": (iron, .9), "gold": (gold, .7), "cloth_red": (cloth, 0), "cloth_blue": (cloth, 0), "cloth_green": (cloth, 0),
 "cloth_neutral": (cloth, 0), "burlap": (burlap, 0), "leather": (leather, .4), "clay": (clay, .4), "ceramic": (ceramic, .4),
 "wax": (wax, .3), "coal": (coal, .35), "ember": (ember, 0), "bone": (bone, .4), "paper": (paper, .3), "leaf": (foliage, 0),
 "leaf_dark": (foliage, 0), "bark": (bark, .35), "bark_dead": (bark, .35), "grass": (grass, 0), "hay": (hay, 0), "rope": (rope, 0),
 "glass_warm": (glass, 0), "water": (water, 0), "rune": (rune, 0),
}
GLOWS = {"ember", "glass_warm", "rune"}     # no occlusion or top tint
WEAR_RADIUS = .016

def make(name):
    """The Blender material for a name in NAMES (cached)."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    dark, light = (_rgb(h) for h in NAMES[name]); pattern, wear = LOOK[name]
    shade = lambda c, f: tuple(min(1, x*f) for x in c[:3]) + (1,)
    m = bpy.data.materials.new(name); m.use_nodes = True
    g = Graph(m.node_tree)
    tone, marks = pattern(g)
    base = g.mix(tone*.8 + g.rnd*.5 - .15, dark, light)
    part = g.rnd*.3 + .85
    base = g.vec("MULTIPLY", base, g.xyz(part, part, part))
    col = base
    for mask, c in marks:
        col = g.mix(mask, col, _rgb(c) if isinstance(c, str) else g.mix(1., base, (c, c, c, 1), "MULTIPLY"))
    if name not in GLOWS:
        geo = g.node("NewGeometry"); normal = S(g, geo.outputs["Normal"])
        ao = g.node("AmbientOcclusion", samples=1); ao.inputs["Distance"].default_value = .15
        open_ = S(g, ao.outputs["AO"])
        if wear:
            bev = g.node("Bevel", samples=2); bev.inputs["Radius"].default_value = WEAR_RADIUS
            bend = 1 - g.vec("DOT_PRODUCT", S(g, bev.outputs[0]), normal, 1)
            # the middle of a chamfer doesn't bend, but solid ends close behind it
            thin = g.node("AmbientOcclusion", samples=1, inside=True); thin.inputs["Distance"].default_value = .013
            chamfer = g.step(.04, .22, 1 - S(g, thin.outputs["AO"]))
            # concave corners bend too, but are occluded
            edge = g.math("MAXIMUM", g.step(.008, .07, bend), chamfer)*g.step(.64, .88, open_)*(g.step(.38, .5, g.noise(9))*.5 + .5)
            # a tile's border isn't a real edge: the neighboring tile continues it
            edge = edge*(1 - g.step(.47, .485, g.rim))
            col = g.mix(edge*wear, col, shade(light, 1.75))
        sep = g.node("SeparateXYZ"); g.put(sep.inputs[0], normal)
        light_ = (g.step(0., 1., open_)*.28 + .72)*(S(g, sep.outputs[2])*.06 + 1.)
        col = g.vec("MULTIPLY", col, g.xyz(light_, light_, light_))
    e = g.node("Emission"); g.put(e.inputs["Color"], col)
    g.l.new(e.outputs[0], g.node("OutputMaterial").inputs[0])
    return m
