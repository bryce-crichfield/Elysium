"""Skeleton archer: the skeleton warrior's bones on the Archer rig, in a torn cowl, with a bone-tipped bow."""
from rig import *
from mathutils import Euler
import skeletonwarrior as sw
from skeletonwarrior import BONE, OLD, RUST, BLADE, CLOTH, RAG, ease, sheet, cloth_weight, wrap
from heroarcher import sweep, ring_y, ring_z, ribbon, arrow, lerp_table, mantle_w, hood_w

LINING = material("ska_lining", "cloth_red", "2A1213", "3C191A")
HIDE = material("ska_hide", "leather", "3A2A20", "56402F")
BOW = material("ska_bow", "wood", "3E2E26", "5E4838")
STRING = material("ska_string", "rope", "A89C80", "C8BC9C")
FLETCH = material("ska_fletch", "cloth_neutral", "57504A", "7A7066")

KNIGHT = Skel(BATTLER + "/Models/Characters/Knight/Knight.skel")

def refit(b, build, move):
    """Runs one of the warrior's builders on its own skeleton, then moves the result onto this one."""
    own, b.skel, s = b.skel, KNIGHT, len(b.verts); build(b); b.skel = own; b.warp(range(s, len(b.verts)), move)

# How the warrior's axial skeleton lands on the taller, narrower Archer: z -> new z, new y offset
AXIS = [(.85, .933, .0), (.897, .975, .0), (1.025, 1.088, -.004), (1.17, 1.182, -.018), (1.45, 1.467, -.021), (1.5, 1.525, -.024), (1.56, 1.60, -.03)]

def on_axis(v):
    z, dy = lerp_table(AXIS, v.z); return v.x, v.y+dy, z + max(0, v.z-AXIS[-1][0])

def on_pelvis(v): return v.x*.9, v.y, .975 + (v.z-.897)*(.9 if v.z > .897 else 1)
def on_chest(v): return v.x*.87, v.y-.021, v.z+.016 - .024*ease(.07, .14, abs(v.x))*ease(1.38, 1.46, v.z)      # shoulders tuck under the cowl
def on_head(v): return v.x, v.y-.03, v.z+.04

def bones(b):
    refit(b, sw.spine, on_axis); refit(b, sw.chest, on_chest); refit(b, sw.pelvis, on_pelvis); refit(b, sw.skull, on_head)
    s = len(b.verts); sw.limbs(b)
    for i in range(s, len(b.verts)):       # the warrior's feet are modeled in place, not from the joints
        if any("Foot" in n or "Toe" in n for n in b.w[i]):
            v = b.verts[i]; b.verts[i] = Vector((v.x - math.copysign(.016, v.x), v.y+.008, v.z*.88))

# ---- cloth
def cowl(b):
    n = 18; rag = (0, .016, -.008, .02, .004, -.012, .012)
    def rim(y, cz, rx, rz, amp=1):
        return [(x, q+amp*rag[i*3 % 7], z) for i, (x, q, z) in enumerate(ring_y((0, y, cz), rx, rz, n, .018, .012, 2.2))]
    edge = rim(-.108, 1.705, .137, .192)
    outer = [edge, rim(-.098, 1.705, .152, .206), ring_y((0, -.04, 1.705), .160, .208, n, .02, 0, 2.2), ring_y((0, .03, 1.705), .160, .206, n, .022, 0, 2.1),
             ring_y((0, .095, 1.712), .142, .186, n, .026), ring_y((0, .15, 1.73), .105, .142, n, .024), ring_y((0, .20, 1.75), .062, .086, n, .012),
             ring_y((0, .245, 1.742), .032, .042, n), [(0, .285, 1.69)]]
    sweep(b, [ring_y((0, -.035, 1.71), .130, .174, n), edge], LINING, weight=hood_w)
    f0 = len(b.faces); sweep(b, outer, CLOTH, weight=hood_w, rnd=.45)
    # torn open over the right of the crown, where the skull shows: quads to drop, or to cut to the triangle listed
    for (ring, col), keep in {(3, 14): (0, 1, 3), (3, 15): (), (3, 16): (0, 1, 2), (4, 14): (0, 2, 3), (4, 15): ()}.items():
        q = f0 + ring*n + col; b.faces[q] = [b.faces[q][j] for j in keep]
    for q in range(len(b.faces)-1, f0-1, -1):
        if not b.faces[q]:
            for l in (b.faces, b.mats, b.parts): del l[q]

    n = 28; torn = (0, -.05, -.012, -.075, .01, -.035, -.09, -.02, -.06)
    def hem(k, r=0):
        def dz(y, i):
            f = ease(.05, .14, abs(y-.02)); return -k*f*.2 + r*torn[i*4 % 9]*(.3+.7*f)
        return dz
    grow = lambda a, i: 1 + .05*(i % 2)
    R = [ring_z((0, .015, 1.56), .088, .092, n), ring_z((0, .015, 1.545), .140, .134, n, hem(.1)), ring_z((0, .018, 1.544), .198, .174, n, hem(.3), 2.2, grow), ring_z((0, .02, 1.526), .240, .188, n, hem(.6, 1), 2.4, grow)]
    lip = [(x*.955, (y-.02)*.94+.02, z+.004) for x, y, z in R[-1]]
    sweep(b, R[::-1], CLOTH, weight=mantle_w, rnd=.6); sweep(b, [lip, R[-1]], LINING, weight=mantle_w)

def loincloth(b):
    fold = lambda x, t: .012*t*math.sin(x*62)
    front = lambda x, t: (x*(1+.18*t), -.103 + 1.6*x*x - .022*t + fold(x, t), 0, -1)
    back = lambda x, t: (-x*(1+.2*t), .14 - 1.6*x*x + .03*t + fold(x+.03, t), 0, 1)
    over = lambda f, d: lambda x, t: (f(x, t)[0], f(x, t)[1]+d, *f(x, t)[2:])
    left, right = (lambda v: cloth_weight(v, 1)), (lambda v: cloth_weight(v, -1))
    sheet(b, [-.105, -.07, -.03, .005, .03], [.71, .62, .69, .57, .66], front, .91, rows=3, mat=RAG, weight=right)
    sheet(b, [-.01, .025, .06, .1], [.6, .66, .58, .74], over(front, .006), .91, rows=3, mat=RAG, weight=left)
    sheet(b, [-.065, -.035, -.005, .025], [.58, .47, .54, .44], over(front, -.014), .915, rows=3, weight=right)      # red strip, on the right flap
    sheet(b, [-.02, .015, .05, .105], [.55, .44, .56, .5], over(back, .007), .91, rows=3, weight=right)
    sheet(b, [-.105, -.07, -.035, .02], [.6, .68, .5, .6], back, .91, rows=3, mat=RAG, weight=left)

# ---- gear
def arms(b):
    y, z = b.at("LeftHand").y, b.at("LeftHand").z; F = dict(bone="LeftForeArm")       # rusted vambrace on the bow arm
    b.loft([((x, y, z), ry, rz) for x, ry, rz in ((.505, .052, .046), (.505, .066, .058), (.525, .062, .054), (.60, .056, .048), (.665, .050, .043), (.682, .056, .049), (.682, .044, .037))], n=10, axis="x", mat=RUST, caps=False, **F)
    for x, r in ((.55, .064), (.64, .056)): b.loft([((x-.009, y, z), r, r*.88), ((x+.009, y, z), r, r*.88)], n=10, axis="x", mat=HIDE, **F)
    for x in (.535, .60, .66): b.tube([(x, y-.004, z+.045), (x+.012, y-.006, z+.085-.012*(x > .6))], [.013, 0], n=5, mat=BLADE, **F)
    E = b.at("RightForeArm"); wrap(b, E+Vector((-.13, 0, 0)), (-1, 0, 0), "RightForeArm", .045, 4, [E+Vector(q) for q in ((-.2, .03, -.035), (-.205, .045, -.07), (-.195, .05, -.11), (-.21, .06, -.15))])
    L = b.at("RightLeg"); wrap(b, L+Vector((-.008, .008, -.27)), (0, 0, 1), "RightLeg", .05, 4, [L+Vector(q) for q in ((-.04, .03, -.14), (-.07, .05, -.17), (-.075, .055, -.21), (-.095, .06, -.25))])

def quiver(b):
    lo, hi = Vector((.12, .218, 1.10)), Vector((-.185, .236, 1.36)); d = (hi-lo).normalized(); Q = dict(bone="Spine2"); at = lambda t: lo + (hi-lo)*t
    b.tube([lo-d*.014, lo, at(.5), hi], [.030, .046, .052, .060], n=9, mat=HIDE, **Q)
    for t, r, m in ((.05, .054, RUST), (.55, .059, RAG), (.95, .068, RUST)): b.tube([at(t)-d*.017, at(t)+d*.017], r, n=9, mat=m, **Q)
    b.tube([hi-d*.004, hi+d*.003], .054, n=9, mat=LINING, **Q)
    u = d.cross(Vector((0, 1, 0))).normalized(); v = d.cross(u)
    for i, (p, q, h) in enumerate([(-.034, -.012, .15), (0, -.032, .175), (.034, -.008, .12), (-.012, .028, .16)]):
        o = u*p + v*q; arrow(b, hi+o*1.5+d*h, hi+o-d*.05, CLOTH if i == 1 else FLETCH, r=.0065, head=False, **Q)
    o = u*.026 + v*.028; b.tube([hi+o-d*.05, hi+o*1.2+d*.075, hi+o*1.2+d*.1+u*.006], [.0065, .0065, 0], n=5, mat="wood_light", **Q)      # snapped
    # strap over the right shoulder and round the ribs
    P = [(-.135, .02, 1.487), (-.085, -.076, 1.448), (-.02, -.120, 1.378), (.05, -.116, 1.30), (.112, -.07, 1.235), (.146, .015, 1.19), (.115, .115, 1.165), (.05, .165, 1.19), (-.07, .172, 1.40), (-.125, .10, 1.488)]
    ribbon(b, P, [Vector((x*1.2, y-.02, .35 if z > 1.44 else 0)) for x, y, z in P], .034, .012, HIDE, closed=True, **Q)
    b.box((.05, .014, .046), (-.02, -.134, 1.378), rot=(0, 45, -4), mat=RUST, bevel=.005, **Q)

def bow(b):
    # Same grip, cant and string line as heroarcher.py, which are measured from the rig's own bow.
    B = dict(bone="Left_arch1"); y0 = .055; grip = Vector((.802, y0, 1.408)); tilt = Euler((math.radians(-17), 0, math.radians(4))).to_matrix()
    def bp(y, x): return grip + tilt @ Vector((x-grip.x, y, y*.103 + (x-.80)*.17))
    key = [(0, .802, .019), (.07, .812, .019), (.16, .850, .026), (.28, .850, .025), (.41, .808, .021), (.53, .748, .018), (.61, .706, .016)]
    half = [(y, *lerp_table(key, y)) for y in (0, .04, .08, .12, .17, .23, .29, .35, .42, .48, .54, .60)]
    path = [(-y, x, r) for y, x, r in half[:0:-1]] + half
    b.tube([bp(y, x) for y, x, _ in path], [r for *_, r in path], n=6, mat=BOW, **B)
    b.tube([bp(-.075, .816), bp(0, .805), bp(.075, .816)], .0235, n=6, mat=RAG, **B)
    for s in (-1, 1):
        b.tube([bp(s*y, x) for y, x in ((.565, .730), (.60, .711), (.64, .690), (.675, .700), (.70, .728), (.712, .755))], [.026, .023, .020, .017, .012, 0], n=6, mat=BONE, **B)      # horn tips
        for y, x, r in ((.115, .832, .030), (.40, .813, .027), (.565, .730, .029)): b.tube([bp(s*(y-.014), x), bp(s*(y+.014), x)], r, n=6, mat=HIDE if y != .40 else CLOTH, **B)
        for y, x, h in ((.20, .872, .055), (.265, .872, .042), (.33, .855, .03)): b.tube([bp(s*y, x-.02), bp(s*(y+.014), x+h)], [.014, 0], n=4, mat=BONE, **B)      # spikes
    b.tube([bp(y, .684) for y in (-.645, -.32, 0, .32, .645)], .0045, n=4, mat=STRING, rnd=.5,
           weight=lambda v: {"Left_arch2": 1-min(1, abs(v.y-y0)/.61), "Left_arch1": min(1, abs(v.y-y0)/.61)})
    n = Vector((-.805, .045, 1.402)); arrow(b, n, n + Vector((-.985, .085, -.135)).normalized()*.66, FLETCH, r=.0072, bone="RightHand")

@character("SkeletonArcher", skel="Archer", clips="Archer", tris=9000)
def skeleton_archer(b):
    bones(b); refit(b, loincloth, on_pelvis); cowl(b); arms(b); quiver(b); bow(b)
