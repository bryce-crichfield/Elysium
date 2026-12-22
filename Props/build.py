"""Runs inside Blender (via run.py): builds, bakes, exports and renders the named props."""
import bpy, sys, os, json, math, time, argparse, importlib, glob, traceback
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.dont_write_bytecode = True
import numpy as np
from mathutils import Vector, Euler
import kit
from studio import *
ap = argparse.ArgumentParser()
ap.add_argument("names"); ap.add_argument("--draft", action="store_true"); ap.add_argument("--threads", type=int, default=4)
ap.add_argument("--materials", default="materials"); ap.add_argument("--out", default=HERE + "/out")
a = ap.parse_args(sys.argv[sys.argv.index("--")+1:])
materials = importlib.import_module(a.materials)
SPEC = json.load(open(HERE + "/spec.json"))["props"]
MODELS = os.path.normpath(HERE + "/../Projects/Battler/Models/Props")
names = a.names.split(",")
for c in {SPEC[n]["category"] for n in names}: importlib.import_module("props." + c.lower())
for d in ("previews", "views", "meta", "textures", "obj"): os.makedirs(f"{a.out}/{d}", exist_ok=True)

# Pieces that meet a neighbor at their border: which coordinates count as border.
_x, _xy = (lambda v: (v[0], 0, 0)), (lambda v: (v[0], v[1], 0))
SEAMS = {**{n: _xy for n in SPEC if n.startswith("Floor_")}, "Ledge_Stone": lambda v: (v[0], v[1], 0) if v[2] > .38 else (0, 0, 0), "Wall_Stone_End": lambda v: (min(v[0], 0), 0, 0),
         **{n: _x for n in ("Wall_Stone", "Wall_Stone_Short", "Wall_Stone_Broken", "Wall_Timber", "Wall_Timber_Short", "Doorway_Stone", "Doorway_Timber",
                            "Window_Stone", "Window_Timber", "Fence_Wood", "Railing_Stone")}}

def to_object(b, name, sharp):
    me = bpy.data.meshes.new(name); me.from_pydata(b.verts, [], b.faces)
    mats = sorted(set(b.mats))
    for m in mats: me.materials.append(materials.make(m))
    me.polygons.foreach_set("material_index", [mats.index(m) for m in b.mats])
    me.attributes.new("lp", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", [x for v in b.lp for x in v])
    me.attributes.new("rnd", "FLOAT", "POINT").data.foreach_set("value", b.rnd)
    if name in SEAMS:
        keep = SEAMS[name]; me.attributes.new("seam", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", [x for v in b.verts for x in keep(v)])
    parts = sorted(set(b.parts))
    me.attributes.new("part", "INT", "FACE").data.foreach_set("value", [parts.index(p) for p in b.parts])
    me.validate(); me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(sharp))
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    return o, parts

def split(o, parts, b, name):
    """One object per part, with its pivot; plus the empties."""
    out = []
    ids = np.empty(len(o.data.polygons), dtype=np.int32); o.data.attributes["part"].data.foreach_get("value", ids)
    for i, p in enumerate(parts):
        q = o if len(parts) == 1 else o.copy()
        if q is not o:
            q.data = o.data.copy(); bpy.context.collection.objects.link(q)
            import bmesh; bm = bmesh.new(); bm.from_mesh(q.data); bm.faces.ensure_lookup_table()
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if ids[f.index] != i], context="FACES"); bm.to_mesh(q.data); bm.free()
        q.name = q.data.name = p or name
        if p in b.pivots:
            q.data.transform(__import__("mathutils").Matrix.Translation(-b.pivots[p])); q.location = b.pivots[p]
        out.append(q)
    if len(parts) > 1:
        bpy.data.objects.remove(o)
        for q, p in zip(out, parts): q.name = q.data.name = p or name
    for k in ("lp", "rnd", "part", "seam"):
        for q in out:
            if k in q.data.attributes: q.data.attributes.remove(q.data.attributes[k])
    for n, loc in b.empties.items():
        e = bpy.data.objects.new(n, None); e.location = loc; bpy.context.collection.objects.link(e); out.append(e)
    return out

def export(objs, name, cat):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    os.makedirs(f"{MODELS}/{cat}", exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=f"{MODELS}/{cat}/{name}.glb", export_format="GLB", use_selection=True, export_yup=True, export_apply=True, export_animations=False)
    bpy.ops.wm.obj_export(filepath=f"{a.out}/obj/{name}.obj", export_selected_objects=True, forward_axis="NEGATIVE_Z", up_axis="Y", export_triangulated_mesh=True, export_materials=True)
    open(f"{a.out}/obj/{name}.mtl", "w").write(f"newmtl {name}\nKa 0 0 0\nKd 1 1 1\nKs 0 0 0\nd 1\nillum 1\nmap_Kd textures/{name}.png\n")

failed = []
def timed(fn, label):
    def wrap(*x, **k):
        t = time.time(); r = fn(*x, **k); PH[label] = PH.get(label, 0) + time.time() - t; return r
    return wrap
scene, to_object, bake, split, export, shoot = (timed(f, f.__name__) for f in (scene, to_object, bake, split, export, shoot))
for name in names:
    t0 = time.time()
    try:
        spec = SPEC[name]; s = scene(a.threads); fn, sharp = kit.REGISTRY[name]
        b = kit.Builder(name); fn(b); o, parts = to_object(b, name, sharp)
        lo = Vector([min(v[i] for v in b.verts) for i in range(3)]); hi = Vector([max(v[i] for v in b.verts) for i in range(3)])
        meta = dict(name=name, category=spec["category"], tris=b.tris(), min=list(lo), max=list(hi), parts=[p or name for p in parts],
                    pivots={k: list(v) for k, v in b.pivots.items()}, empties=b.empties, tex=spec["tex"])
        json.dump(meta, open(f"{a.out}/meta/{name}.json", "w"), indent=1)
        if a.draft:
            for m in o.data.materials:   # show the albedo lit
                n = m.node_tree.nodes; em = next(x for x in n if x.type == "EMISSION"); src = em.inputs["Color"].links
                p = n.new("ShaderNodeBsdfDiffuse"); out = next(x for x in n if x.type == "OUTPUT_MATERIAL")
                if src: m.node_tree.links.new(src[0].from_socket, p.inputs["Color"])
                m.node_tree.links.new(p.outputs[0], out.inputs[0])
        else:
            drop_slivers(o.data); bake(s, o, name, spec["tex"], f"{a.out}/textures/{name}.png"); objs = split(o, parts, b, name); export(objs, name, spec["category"])
        cam, sun = stage(s, lo, hi, a.draft)
        px, smp = (224, 24)
        for tag, yaw, pitch in (("iso0", 45, 35), ("iso1", 135, 35), ("iso2", 225, 35), ("iso3", 315, 35), ("front", 0, 5), ("top", 0, 89.9)):
            shoot(s, cam, sun, lo, hi, yaw, pitch, f"{a.out}/views/{name}_{tag}.png", px, smp)
        if not a.draft: shoot(s, cam, sun, lo, hi, 45, 35, f"{a.out}/previews/{name}.png", 384, 16, 1.25, True)
        print(f"@@ {name}: {b.tris()}/{spec['tris']} tris, size {tuple(round(x, 3) for x in hi-lo)} want {spec['size']} {spec['mode']}, min {tuple(round(x, 3) for x in lo)}, {time.time()-t0:.1f}s " + " ".join(f"{k}={v:.1f}" for k, v in PH.items()), flush=True); PH.clear()
    except Exception:
        failed.append(name); print(f"@@ {name}: FAILED\n" + "\n".join("@@   " + x for x in traceback.format_exc().splitlines()[-6:]), flush=True)
sys.exit(1 if failed else 0)
