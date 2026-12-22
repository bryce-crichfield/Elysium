"""Blender: ray-casts exported GLBs from the game's viewing angles and reports visible back faces.
The engine draws them (culling is off for models), but they are lit from the wrong side. blender -b --python check_faces.py -- Name,Name"""
import bpy, sys, os, json, math
from mathutils import Vector, Euler
from mathutils.bvhtree import BVHTree
HERE = os.path.dirname(os.path.abspath(__file__)); BATTLER = os.path.normpath(HERE + "/../Projects/Battler"); spec = json.load(open(HERE + "/spec.json"))["props"]
for n in sys.argv[sys.argv.index("--")+1].split(","):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=f"{BATTLER}/Models/Props/{spec[n]['category']}/{n}.glb")
    V, F = [], []
    for o in bpy.data.objects:
        if o.type != "MESH": continue
        k = len(V); V += [o.matrix_world @ v.co for v in o.data.vertices]; F += [[k+i for i in p.vertices] for p in o.data.polygons]
    t = BVHTree.FromPolygons(V, F); c = sum(V, Vector())/len(V); R = max((v-c).length for v in V); N = 110; res = {}
    for yaw in range(0, 360, 45):
        e = Euler((math.radians(57), 0, math.radians(yaw))).to_matrix(); d = -(e @ Vector((0, 0, 1))); hit = bad = 0; at = []
        for i in range(N):
            for j in range(N):
                p, nn, f, _ = t.ray_cast(c + e @ Vector((((i+.5)/N*2-1)*R, ((j+.5)/N*2-1)*R, 3*R)), d)
                if p is None: continue
                hit += 1
                if nn.dot(d) > 1e-3: bad += 1; at.append(p)
        if bad: res[yaw] = (bad, hit, tuple(round(x, 2) for x in at[len(at)//2]))
    tot = sum(r[0] for r in res.values())
    print(f"@@ {n}: {tot} back-face hits " + " ".join(f"yaw{y}:{b}/{h}@{p}" for y, (b, h, p) in res.items()) if tot else f"@@ {n}: ok", flush=True)
