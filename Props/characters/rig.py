"""Modeling helpers for skinned characters: kit.Builder plus bone weights, on an existing .skel.

    @character("HeroKnight", skel="Knight", clips="Knight", tris=8000, tex=1024)
    def knight(b):
        with b.mirrored():                                        # +x (Left*) side; also makes Right*
            b.limb(["LeftUpLeg", "LeftLeg", "LeftFoot"], [.09, .07, .05], mat="cloth_blue")
            b.box((.1, .12, .1), b.at("LeftLeg"), mat="steel", bone="LeftLeg")   # rigid plate

Blender axes: Z up, the character faces -Y, its left hand is +X. Model in the bind pose (a T-pose):
b.at(bone) is a joint's position. Every primitive of kit.Builder works and takes one of
    bone="Head"                     rigid: all of the part follows that bone
    bones=["LeftArm","LeftForeArm"] soft: each vertex blends the listed bones by distance (soft= width)
    weight=lambda v: {"Hips": .3, "Spine": .7}
"""
import sys, os, math, contextlib
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, bmesh
from mathutils import Vector
import kit, materials
from formats import Skel
BATTLER = os.path.normpath(HERE + "/../../Projects/Battler")
REGISTRY = {}

def character(name, skel, clips, tris, tex=1024, sharp=50):
    """skel/clips: folders under Models/Characters and Animations whose rig this character uses."""
    def wrap(fn): REGISTRY[name] = dict(fn=fn, skel=skel, clips=clips, tris=tris, tex=tex, sharp=sharp); return fn
    return wrap

def material(name, like, dark, light):
    """A new material: the pattern of an existing one (`like`) in your own colors ("RRGGBB")."""
    materials.NAMES[name] = (dark, light); materials.LOOK[name] = materials.LOOK[like]
    if like in materials.GLOWS: materials.GLOWS = type(materials.GLOWS)(list(materials.GLOWS) + [name])
    return name

def swap(bone):
    for a, c in (("Left", "Right"), ("L_", "R_")):
        if bone.startswith(a): return c + bone[len(a):]
        if bone.startswith(c): return a + bone[len(c):]
    return bone

class CharBuilder(kit.Builder):
    def __init__(self, name, skel):
        super().__init__(name); self.skel, self.w = skel, []
    def at(self, bone, dx=0, dy=0, dz=0):
        p = self.skel.pos(bone); return Vector((p[0]+dx, -p[2]+dy, p[1]+dz))
    def tail(self, bone):
        """The far end of a bone: its main child, or a short stub past its parent's direction."""
        kids = [c for c in self.skel.children(bone) if "joint" not in c and "arch" not in c]
        for want in ("Spine", "Neck", "Head", "HeadTop", "Middle1", bone.rstrip("0123456789"), "ForeArm", "Hand", "Leg", "Foot", "Toe"):
            for c in kids:
                if want in c and "Eye" not in c: return self.at(c)
        if kids: return self.at(kids[0])
        i = self.skel.parent[self.skel.index[bone]]
        return self.at(bone) + (self.at(bone) - self.at(self.skel.names[i])).normalized()*.03 if i >= 0 else self.at(bone)

    # ---- weights
    def weigh(self, idx, bone=None, bones=None, weight=None, soft=.03):
        """Sets the weights of already-added vertices."""
        if bone: bones = [bone]
        for n in bones or []: assert n in self.skel.index, f"no bone '{n}' in this skeleton"
        seg = [(n, self.at(n), self.tail(n)) for n in bones or []]
        for i in idx:
            v = self.verts[i]
            if weight: w = weight(v)
            elif len(seg) == 1: w = {bones[0]: 1.}
            else:
                d = {}
                for n, a, c in seg:
                    u = c - a; k = max(0, min(1, (v-a).dot(u)/max(u.length_squared, 1e-9))); d[n] = (v - a - u*k).length
                lo = min(d.values()); w = {n: math.exp(-(x-lo)/soft) for n, x in d.items()}
            w = dict(sorted(((n, x) for n, x in w.items() if x > .01), key=lambda q: -q[1])[:4]); s = sum(w.values())
            assert s > 0, "a vertex has no weight"
            self.w[i] = {n: x/s for n, x in w.items()}

    def _add(self, bm, loc, rot, mat, bone=None, bones=None, weight=None, soft=.03, **k):
        assert bone or bones or weight, "give every part bone=, bones= or weight="
        idx = super()._add(bm, loc, rot, mat, **k); self.w += [None]*len(idx)
        self.weigh(idx, bone, bones, weight, soft); return idx

    @contextlib.contextmanager
    def mirrored(self):
        """Everything added inside is repeated across x=0 with Left* and Right* bones swapped."""
        v0, f0 = len(self.verts), len(self.faces); yield
        n = len(self.verts)
        for i in range(v0, n):
            v = self.verts[i]; self.verts.append(Vector((-v.x, v.y, v.z))); self.lp.append(self.lp[i].copy()); self.rnd.append(self.rnd[i])
            self.w.append({swap(k): x for k, x in self.w[i].items()})
        for i in range(f0, len(self.faces)):
            self.faces.append([j-v0+n for j in reversed(self.faces[i])]); self.mats.append(self.mats[i]); self.parts.append(self.parts[i])

    # ---- organic shapes
    def loft(self, rings, n=12, mat="cloth_red", power=2, caps=True, axis="z", **k):
        """Skin through elliptical sections, listed bottom to top: (center, rx, ry) each. power 2 = ellipse,
        3-4 = boxier. Torsos, robes, helmets, boots. axis "x": sections stand across an arm, listed from the
        body outward, with rx along y and ry along z. A ring of radius 0 closes to a point."""
        bm = bmesh.new(); R = []
        for c, rx, ry in rings:
            c = Vector(c)
            if rx <= 1e-6 and ry <= 1e-6: R.append([bm.verts.new(c)]); continue
            r = []
            for i in range(n):
                a = 2*math.pi*(i+.5)/n; u, v = math.cos(a), math.sin(a); s = (abs(u)**power + abs(v)**power)**(-1/power)
                r.append(bm.verts.new(c + (Vector((u*s*rx, v*s*ry, 0)) if axis == "z" else Vector((0, u*s*rx, v*s*ry)))))
            R.append(r)
        for a, c in zip(R, R[1:]):
            for i in range(n):
                j = (i+1) % n
                if len(a) == 1 and len(c) == 1: continue
                bm.faces.new((a[0], c[j], c[i]) if len(a) == 1 else (a[i], a[j], c[0]) if len(c) == 1 else (a[i], a[j], c[j], c[i]))
        if caps:
            if len(R[0]) > 1: bm.faces.new(R[0][::-1])
            if len(R[-1]) > 1: bm.faces.new(R[-1])
        return self._add(bm, (0,0,0), (0,0,0), mat, **k)

    def limb(self, chain, radii, n=8, mat="cloth_red", rings=3, end=None, start=0., **k):
        """A soft tube through the joints of `chain` (radius at each), with extra rings at the bends. `end`: where
        it stops (default: the last joint); start: how far past the first joint it begins. Weighted along the chain."""
        P = [self.at(c) for c in chain];
        if end is not None: P[-1] = Vector(end)
        P[0] = P[0] + (P[1]-P[0]).normalized()*start; pts, rs = [], []
        for i in range(len(P)-1):
            ks = sorted({j/rings for j in range(rings)} | ({.12} if i else set()) | ({.88} if i < len(P)-2 else set()))
            for t in ks: pts.append(P[i].lerp(P[i+1], t)); rs.append(radii[i] + (radii[i+1]-radii[i])*t)
        pts.append(P[-1]); rs.append(radii[-1])
        if not any(q in k for q in ("bone", "bones", "weight")): k["bones"] = chain[:-1] if len(chain) > 2 else chain[:1]
        return self.tube(pts, rs, n=n, mat=mat, **k)

    def blob(self, parts, voxel=.012, tris=600, smooth=6, mat="skin", **k):
        """One smooth organic surface around tapered capsules [(p0, p1, r0, r1), ...], merged and reduced to about
        `tris`. Heads, hands, muscles, skulls, beards. p0 == p1 makes a ball."""
        import bpy
        bm = bmesh.new()
        for p0, p1, r0, r1 in parts:
            p0, p1 = Vector(p0), Vector(p1); d = p1-p0; m = max(1, int(d.length/(min(r0, r1)*.35))) if d.length > 1e-6 else 0
            for i in range(m+1):
                t = i/m if m else 0; g = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=r0+(r1-r0)*t)
                bmesh.ops.translate(bm, verts=g["verts"], vec=p0.lerp(p1, t))
        me = bpy.data.meshes.new("blob"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("blob", me); bpy.context.collection.objects.link(o)
        a = o.modifiers.new("r", "REMESH"); a.mode = "VOXEL"; a.voxel_size = voxel
        a = o.modifiers.new("s", "SMOOTH"); a.iterations = smooth; a.factor = .5
        def evaluated():
            bpy.context.view_layer.update(); return o.evaluated_get(bpy.context.evaluated_depsgraph_get())
        count = sum(len(p.vertices)-2 for p in evaluated().data.polygons)
        a = o.modifiers.new("d", "DECIMATE"); a.ratio = min(1, tris/max(count, 1))
        bm = bmesh.new(); bm.from_mesh(evaluated().data); bpy.data.objects.remove(o); bpy.data.meshes.remove(me)
        return self._add(bm, (0,0,0), (0,0,0), mat, **k)

    def hand(self, mat="skin", r=.017, n=5, palm=(.09, .032), **k):
        """The LEFT hand (use inside mirrored()): palm and five jointed fingers on the rig's finger bones.
        n sides per finger. Pass mat="leather" for gloves. About 250 tris at n=5."""
        w, m = self.at("LeftHand"), self.at("LeftHandMiddle1"); L = m.x - w.x
        self.loft([((w.x-.01, w.y, w.z), palm[0]*.36, palm[1]*.6), ((w.x+L*.45, w.y, w.z), palm[0]*.5, palm[1]*.62), ((m.x+.008, m.y, m.z), palm[0]*.5, palm[1]*.45)],
                  n=8, power=3, axis="x", mat=mat, bone="LeftHand", **k)
        for f in ("Thumb", "Index", "Middle", "Ring", "Pinky"):
            c = [q for q in (f"LeftHand{f}{i}" for i in range(1, 5)) if q in self.skel.index]
            if len(c) < 3: continue
            p = [self.at(q) for q in c]; q = r*(1.12 if f == "Thumb" else .85 if f == "Pinky" else 1)
            if len(p) == 3: p.append(p[2] + (p[2]-p[1])*.8)
            self.tube(p, [q, q, q*.92, q*.7], n=n, mat=mat, bones=c[:3], soft=.008, **k)
