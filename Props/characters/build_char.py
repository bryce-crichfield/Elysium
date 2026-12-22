"""Runs inside Blender (via run_char.py): builds, bakes and exports characters, then renders the exported files."""
import bpy, sys, os, json, math, time, argparse, importlib, glob, traceback
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]; sys.dont_write_bytecode = True
import numpy as np
from mathutils import Vector, Matrix, Euler
import rig, materials
from studio import *
from formats import Skel, Anim, Mesh, VERTEX
ap = argparse.ArgumentParser(); ap.add_argument("name"); ap.add_argument("module"); ap.add_argument("--draft", action="store_true"); ap.add_argument("--view", default="turn,poses")
ap.add_argument("--threads", type=int, default=4); ap.add_argument("--out", default=os.path.dirname(HERE) + "/out/characters"); ap.add_argument("--close", default="")
a = ap.parse_args(sys.argv[sys.argv.index("--")+1:]); B = rig.BATTLER; os.makedirs(a.out, exist_ok=True)
YUP = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], float)      # Blender -> engine

def to_mesh(b, name, sharp):
    me = bpy.data.meshes.new(name); me.from_pydata(b.verts, [], b.faces); mats = sorted(set(b.mats))
    for m in mats: me.materials.append(materials.make(m))
    me.polygons.foreach_set("material_index", [mats.index(m) for m in b.mats])
    me.attributes.new("lp", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", [x for v in b.lp for x in v])
    me.attributes.new("rnd", "FLOAT", "POINT").data.foreach_set("value", b.rnd)
    me.attributes.new("vid", "INT", "POINT").data.foreach_set("value", list(range(len(b.verts))))
    me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(sharp))
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o); return o

def write(o, b, skel, name, folder):
    me = o.data; me.calc_loop_triangles(); n = len(me.loop_triangles)*3
    vid = np.empty(len(me.vertices), np.int32); me.attributes["vid"].data.foreach_get("value", vid)
    vi = np.array([t.vertices for t in me.loop_triangles]).ravel(); li = np.array([t.loops for t in me.loop_triangles]).ravel()
    co = np.empty(len(me.vertices)*3, np.float32); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
    nr = np.empty(len(me.loops)*3, np.float32); me.corner_normals.foreach_get("vector", nr); nr = nr.reshape(-1, 3)
    uv = np.empty(len(me.loops)*2, np.float32); me.uv_layers.active.data.foreach_get("uv", uv); uv = uv.reshape(-1, 2)
    v = np.zeros(n, VERTEX); v["pos"] = co[vi] @ YUP.T; v["nrm"] = nr[li] @ YUP.T; v["uv"] = np.c_[uv[li, 0], 1-uv[li, 1]]
    for i, k in enumerate(vid[vi]):
        for q, (bone, w) in enumerate(b.w[k].items()): v["j"][i, q] = skel.index[bone]; v["w"][i, q] = w
    v, idx = np.unique(v, return_inverse=True); idx = idx.reshape(-1).astype("<u4")
    import struct; st = lambda t: struct.pack("<H", len(t.encode())) + t.encode()
    buf = b"MESH" + struct.pack("<IIIII", 1, len(v), n, 1, len(skel.names)) + st(name) + st(name) + struct.pack("<4f", 1, 1, 1, 1) + st(name + "_tex.png") + struct.pack("<II", 0, n)
    open(f"{folder}/{name}.mesh", "wb").write(buf + v.tobytes() + idx.tobytes())

def posed_copies(jobs, base, verts, W, J, skel, mat_mesh):
    """One object per (pose, x, y, yaw): the bind mesh with skinned positions, laid out on a grid."""
    H = np.c_[verts @ YUP.T, np.ones(len(verts))]
    for pose, at, yaw in jobs:
        M = np.tile(np.eye(4), (len(skel.names), 1, 1)) if pose is None else skel.skin(pose)[0]
        p = np.einsum("vk,vkij,vj->vi", W, M[J], H)[:, :3] @ YUP
        if pose is not None: h = pose[skel.index["Hips"]][0]; p -= (h[0], -h[2], 0)      # clips travel; keep the figure in its cell
        me = mat_mesh.copy(); me.vertices.foreach_set("co", p.astype(np.float32).ravel()); me.update()
        o = bpy.data.objects.new("p", me); o.location = at; o.rotation_euler = (0, 0, math.radians(yaw)); bpy.context.collection.objects.link(o)

def picture(s, name, tag, verts, W, J, skel, mesh, cells, cols, pitch, step, px, zoom=None):
    """Renders cells [(pose, yaw)] on a grid with a front-facing camera at `pitch`."""
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    rows = -(-len(cells)//cols); e = Euler((math.radians(90-pitch), 0, 0)); R = e.to_matrix(); up, right = R @ Vector((0, 1, 0)), Vector((1, 0, 0))
    jobs = [(p, right*((i % cols)-(cols-1)/2)*step[0] - up*(i//cols-(rows-1)/2)*step[1], yaw) for i, (p, yaw) in enumerate(cells)]
    posed_copies(jobs, None, verts, W, J, skel, mesh)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); cam.data.type = "ORTHO"; cam.data.clip_end = 200; cam.rotation_euler = e
    c = Vector((0, 0, zoom[0] if zoom else .92)); cam.location = c + R @ Vector((0, 0, 60)); s.collection.objects.link(cam); s.camera = cam
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); sun.data.energy = 3; sun.data.color = (1, .9, .76); sun.data.angle = .1; sun.rotation_euler = Euler((math.radians(50), 0, math.radians(-35))); s.collection.objects.link(sun)
    w, h = cols*step[0], rows*step[1]; s.render.resolution_x = px; s.render.resolution_y = int(px*h/w); cam.data.ortho_scale = max(w, h)
    s.cycles.samples = 20; s.cycles.use_denoising = True; s.render.filepath = f"{a.out}/{name}_{tag}.png"; bpy.ops.render.render(write_still=True)

t0 = time.time()
try:
    s = scene(a.threads); importlib.import_module(a.module); C = rig.REGISTRY[a.name]
    skel = Skel(f"{B}/Models/Characters/{C['skel']}/{C['skel']}.skel"); b = rig.CharBuilder(a.name, skel); C["fn"](b)
    o = to_mesh(b, a.name, C["sharp"]); folder = f"{B}/Models/Characters/{a.name}"
    if a.draft:
        for m in o.data.materials:
            n = m.node_tree.nodes; src = next(x for x in n if x.type == "EMISSION").inputs["Color"].links; p = n.new("ShaderNodeBsdfDiffuse")
            if src: m.node_tree.links.new(src[0].from_socket, p.inputs["Color"])
            m.node_tree.links.new(p.outputs[0], next(x for x in n if x.type == "OUTPUT_MATERIAL").inputs[0])
        mesh = o.data; verts = np.array([tuple(v) for v in b.verts])
        J = np.zeros((len(verts), 4), int); W = np.zeros((len(verts), 4))
        for i, w in enumerate(b.w):
            for q, (bone, x) in enumerate(w.items()): J[i, q] = skel.index[bone]; W[i, q] = x
    else:
        os.makedirs(folder, exist_ok=True); drop_slivers(o.data); bake(s, o, a.name, C["tex"], f"{folder}/{a.name}_tex.png"); write(o, b, skel, a.name, folder)
        open(f"{folder}/{a.name}.skel", "wb").write(open(f"{B}/Models/Characters/{C['skel']}/{C['skel']}.skel", "rb").read())
        # From here on, only the files just written.
        m = Mesh(f"{folder}/{a.name}.mesh"); skel = Skel(f"{folder}/{a.name}.skel"); verts = m.v["pos"] @ YUP; J, W = m.v["j"].astype(int), m.v["w"].astype(float)
        mesh = bpy.data.meshes.new("x"); mesh.from_pydata(verts, [], m.i.tolist()); mesh.shade_smooth()
        l = mesh.uv_layers.new(); q = m.v["uv"][m.i.ravel()]; l.data.foreach_set("uv", np.c_[q[:, 0], 1-q[:, 1]].ravel()); mesh.materials.append(o.data.materials[0])
        im = bpy.data.images.load(f"{folder}/{m.subs[0]['tex']}"); next(x for x in mesh.materials[0].node_tree.nodes if x.type == "TEX_IMAGE").image = im
        mesh.normals_split_custom_set_from_vertices((m.v["nrm"] @ YUP).tolist())
    clips = [(os.path.basename(f)[:-5], Anim(f)) for f in sorted(glob.glob(f"{B}/Animations/{C['clips']}/*.anim"))]
    idle = next(c for n, c in clips if n.endswith("Idle")); tb = time.time()
    if "turn" in a.view: picture(s, a.name, "turn", verts, W, J, skel, mesh, [(None, 0), (None, 90), (None, 180)] + [(idle.pose(skel, 0), y) for y in (-45, 45, 135, 225, 0, 180)], 3, 12, (2.4, 2.3), 1200)
    if "poses" in a.view: picture(s, a.name, "poses", verts, W, J, skel, mesh, [(c.pose(skel, int((c.frames-1)*k)), -45) for n, c in clips for k in (.1, .3, .5, .7, .95)], 5, 30, (2.5, 2.3), 1250)
    if "head" in a.view:
        z = b.at("Head").z + .06; picture(s, a.name, "head", verts, W, J, skel, mesh, [(None, y) for y in (0, -45, 90, 180)], 4, 8, (.55, .6), 1300, (z,))
        print("@@ (head view: cells crop neighbors' arms; judge the face only)")
    if "game" in a.view: picture(s, a.name, "game", verts, W, J, skel, mesh, [(idle.pose(skel, 0), y) for y in (-45, 45, 135, 225)], 4, 30, (2.2, 2.4), 1340)
    lo, hi = verts.min(0), verts.max(0)
    print(f"@@ {a.name}: {b.tris()}/{C['tris']} tris, bind bounds {lo.round(2)} {hi.round(2)}, clips {[n for n, _ in clips]}, build {tb-t0:.0f}s, views {time.time()-tb:.0f}s")
except Exception:
    print("\n".join("@@ " + x for x in traceback.format_exc().splitlines()[-8:])); sys.exit(1)
