"""Modeling helpers for props. Blender axes: Z up, front -Y. See spec.json.

    @prop("Crate_A")
    def crate_a(b):
        b.box((.45, .45, .45), (0, 0, .225), mat="wood")

Common arguments: loc = center (cyl/lathe/prism: see each), rot = XYZ Euler DEGREES about loc,
mat = name in materials.NAMES, part = node name (None = main mesh), rnd = 0..1 color variation
(random if None), lp_origin = the pattern's origin in prop space (default: per-part random offset).
"""
import math, random
import bmesh
from mathutils import Matrix, Vector, Euler, noise

REGISTRY = {}

def prop(name, sharp=40):
    """Registers a builder function. Edges bent more than `sharp` degrees shade hard."""
    def wrap(fn):
        REGISTRY[name] = (fn, sharp); return fn
    return wrap

class Builder:
    def __init__(self, name):
        self.name = name
        self.rng = random.Random(name)      # deterministic: use b.rng, never random.*
        self.verts, self.faces, self.mats, self.parts = [], [], [], []
        self.lp, self.rnd = [], []
        self.pivots, self.empties = {}, {}

    # ---- primitives. All return the slice of vertex indices they added.
    def box(self, size, loc=(0,0,0), rot=(0,0,0), mat="wood", bevel=0, taper=(1,1), jitter=0, skip="", **k):
        """Box centered on loc. taper scales the top's (x, y). jitter moves corners randomly.
        skip drops hidden faces: any of "-x +x -y +y -z +z". bevel: 12 -> 44 tris."""
        bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
        for v in bm.verts:
            t = taper if v.co.z > 0 else (1, 1)
            v.co = Vector((v.co.x*size[0]*t[0], v.co.y*size[1]*t[1], v.co.z*size[2]))
            if jitter: v.co += Vector([self.rng.uniform(-jitter, jitter) for _ in range(3)])
        bm.normal_update()
        self._skip(bm, skip)
        if bevel: bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=1, affect="EDGES", profile=.5)
        return self._add(bm, loc, rot, mat, **k)

    def cyl(self, r, h, loc=(0,0,0), rot=(0,0,0), mat="wood", r2=None, n=10, bevel=0, skip="", **k):
        """Cylinder/cone along Z centered on loc; r bottom, r2 top. skip: "-z +z" caps."""
        r2 = r if r2 is None else r2
        bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=n, radius1=r, radius2=r2, depth=h)
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-6)
        bm.normal_update()
        self._skip(bm, skip, caps=True)
        if bevel:
            es = [e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) < 1e-6]
            bmesh.ops.bevel(bm, geom=es, offset=bevel, segments=1, affect="EDGES", profile=.5)
        return self._add(bm, loc, rot, mat, **k)

    def lathe(self, profile, loc=(0,0,0), rot=(0,0,0), mat="wood", n=12, **k):
        """Revolves [(r, z), ...] (listed bottom to top along the OUTSIDE; continue down the inside
        for a hollow vessel) about Z. r=0 closes to a point. Profile z is relative to loc."""
        bm = bmesh.new(); rings = []
        for r, z in profile:
            if r <= 1e-6: rings.append([bm.verts.new((0, 0, z))])
            else: rings.append([bm.verts.new((r*math.cos(2*math.pi*i/n), r*math.sin(2*math.pi*i/n), z)) for i in range(n)])
        for a, c in zip(rings, rings[1:]):
            for i in range(n):
                j = (i+1) % n
                if len(a) == 1 and len(c) == 1: continue
                if len(a) == 1: bm.faces.new((a[0], c[j], c[i]))
                elif len(c) == 1: bm.faces.new((a[i], a[j], c[0]))
                else: bm.faces.new((a[i], a[j], c[j], c[i]))
        return self._add(bm, loc, rot, mat, **k)

    def prism(self, pts, depth, loc=(0,0,0), rot=(0,0,0), mat="wood", bevel=0, skip="", **k):
        """Polygon [(x, z), ...] in the XZ plane (either winding, may be concave), extruded `depth`
        along Y and centered on loc's y. skip: "-y +y"."""
        area = sum(a[0]*c[1]-c[0]*a[1] for a, c in zip(pts, pts[1:]+pts[:1]))
        if area < 0: pts = pts[::-1]
        bm = bmesh.new()
        f = [bm.verts.new((x, -depth/2, z)) for x, z in pts]; g = [bm.verts.new((x, depth/2, z)) for x, z in pts]
        bm.faces.new(f); bm.faces.new(g[::-1])
        for i in range(len(pts)):
            j = (i+1) % len(pts); bm.faces.new((f[j], f[i], g[i], g[j]))
        bm.normal_update(); self._skip(bm, skip)
        if bevel: bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=1, affect="EDGES", profile=.5)
        return self._add(bm, loc, rot, mat, **k)

    def tube(self, path, r, n=6, mat="iron", closed=False, caps=True, **k):
        """Tube through 3D points; r is a radius or one per point (0 at an end makes a tip)."""
        pts = [Vector(p) for p in path]; rs = list(r) if hasattr(r, "__len__") else [r]*len(pts)
        bm = bmesh.new(); rings = []; up = None
        for i, p in enumerate(pts):
            a = pts[i-1] if (i or closed) else p; c = pts[(i+1) % len(pts)] if (i < len(pts)-1 or closed) else p
            t = (c - a).normalized()
            if up is None: up = t.orthogonal().normalized()
            up = (up - t*up.dot(t)).normalized(); side = t.cross(up)
            if rs[i] <= 1e-6: rings.append([bm.verts.new(p)])
            else: rings.append([bm.verts.new(p + (up*math.cos(2*math.pi*j/n) + side*math.sin(2*math.pi*j/n))*rs[i]) for j in range(n)])
        for a, c in zip(rings, rings[1:] + ([rings[0]] if closed else [])):
            for i in range(n):
                j = (i+1) % n
                if len(a) == 1: bm.faces.new((a[0], c[j], c[i]))
                elif len(c) == 1: bm.faces.new((a[i], a[j], c[0]))
                else: bm.faces.new((a[i], a[j], c[j], c[i]))
        if caps and not closed:
            if len(rings[0]) > 2: bm.faces.new(rings[0][::-1])
            if len(rings[-1]) > 2: bm.faces.new(rings[-1])
        return self._add(bm, (0,0,0), (0,0,0), mat, **k)

    def torus(self, R, r, loc=(0,0,0), rot=(0,0,0), mat="iron", n=12, m=4, **k):
        """Ring in the XY plane about Z."""
        bm = bmesh.new()
        g = [[bm.verts.new(((R+r*math.cos(2*math.pi*j/m))*math.cos(2*math.pi*i/n), (R+r*math.cos(2*math.pi*j/m))*math.sin(2*math.pi*i/n), r*math.sin(2*math.pi*j/m))) for j in range(m)] for i in range(n)]
        for i in range(n):
            for j in range(m): bm.faces.new((g[i][j], g[(i+1)%n][j], g[(i+1)%n][(j+1)%m], g[i][(j+1)%m]))
        return self._add(bm, loc, rot, mat, **k)

    def rock(self, size, loc=(0,0,0), rot=(0,0,0), mat="stone", sub=1, rough=.25, flat_base=False, **k):
        """Faceted lump (sub 1: 20 tris, 2: 80, 3: 320) of overall size (x, y, z), centered on loc.
        flat_base clamps its bottom fifth flat. Also good for foliage clumps and coals."""
        bm = bmesh.new(); bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1)
        off = Vector([self.rng.uniform(-50, 50) for _ in range(3)])
        for v in bm.verts: v.co *= 1 + rough*noise.noise(v.co*1.3 + off)*1.6 + rough*.3*self.rng.uniform(-1, 1)
        if flat_base:
            lo = min(v.co.z for v in bm.verts); cut = lo + .2*(max(v.co.z for v in bm.verts)-lo)
            for v in bm.verts: v.co.z = max(v.co.z, cut)
        for a in range(3):
            lo, hi = min(v.co[a] for v in bm.verts), max(v.co[a] for v in bm.verts)
            for v in bm.verts: v.co[a] = ((v.co[a]-lo)/(hi-lo)-.5)*size[a]
        return self._add(bm, loc, rot, mat, **k)

    def grid(self, sx, sy, nx, ny, height, loc=(0,0,0), rot=(0,0,0), mat="dirt", **k):
        """Sheet facing +Z, nx by ny cells; height(x, y) -> z. One-sided."""
        bm = bmesh.new()
        g = [[bm.verts.new((sx*(i/nx-.5), sy*(j/ny-.5), height(sx*(i/nx-.5), sy*(j/ny-.5)))) for i in range(nx+1)] for j in range(ny+1)]
        for j in range(ny):
            for i in range(nx): bm.faces.new((g[j][i], g[j][i+1], g[j+1][i+1], g[j+1][i]))
        return self._add(bm, loc, rot, mat, **k)

    def mesh(self, verts, faces, loc=(0,0,0), rot=(0,0,0), mat="wood", **k):
        """Raw geometry; faces counter-clockwise seen from outside."""
        bm = bmesh.new(); vs = [bm.verts.new(v) for v in verts]
        for f in faces: bm.faces.new([vs[i] for i in f])
        return self._add(bm, loc, rot, mat, **k)

    # ---- editing and nodes
    def warp(self, idx, fn):
        """Moves already-added vertices: fn(Vector) -> (x, y, z). Use to bend, sag or twist."""
        for i in idx: self.verts[i] = Vector(fn(self.verts[i].copy()))
    def pivot(self, part, loc):
        """Where a named part's node origin sits (prop space). Its geometry stays put."""
        self.pivots[part] = Vector(loc)
    def empty(self, name, loc): self.empties[name] = tuple(loc)
    def tris(self): return sum(len(f)-2 for f in self.faces)

    # ---- internals
    @staticmethod
    def _skip(bm, skip, caps=False):
        want = set(skip.split())
        if not want: return
        kill = []
        for f in bm.faces:
            a = max(range(3), key=lambda i: abs(f.normal[i]))
            if caps and abs(f.normal.z) < .999: continue
            if ("+" if f.normal[a] > 0 else "-") + "xyz"[a] in want: kill.append(f)
        bmesh.ops.delete(bm, geom=kill, context="FACES")

    def _add(self, bm, loc, rot, mat, part=None, rnd=None, lp_origin=None):
        bm.verts.index_update(); base = len(self.verts)
        co = [v.co.copy() for v in bm.verts]
        ext = [max(c[a] for c in co) - min(c[a] for c in co) for a in range(3)]
        order = sorted(range(3), key=lambda a: -ext[a])
        M = Matrix.Translation(loc) @ Euler([math.radians(a) for a in rot]).to_matrix().to_4x4()
        off = Vector([self.rng.uniform(0, 20) for _ in range(3)])
        rnd = self.rng.random() if rnd is None else rnd
        for c in co:
            w = M @ c; self.verts.append(w)
            q = (w - Vector(lp_origin)) if lp_origin is not None else c
            self.lp.append(Vector((q[order[0]], q[order[1]], q[order[2]])) + (Vector() if lp_origin is not None else off))
            self.rnd.append(rnd)
        for f in bm.faces:
            self.faces.append([base+v.index for v in f.verts]); self.mats.append(mat); self.parts.append(part or "")
        bm.free()
        return range(base, len(self.verts))
