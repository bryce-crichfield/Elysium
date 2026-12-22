"""Blender scene, bake and camera helpers shared by the prop and character builders."""
import bpy, math, time
from mathutils import Vector, Euler

PH = {}   # seconds per phase

def scene(threads):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene; s.render.engine = "CYCLES"; s.cycles.device = "CPU"
    s.render.threads_mode = "FIXED"; s.render.threads = threads; s.render.use_persistent_data = True
    s.view_settings.view_transform = "Standard"
    s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True
    s.world.node_tree.nodes["Background"].inputs[0].default_value = (.42, .5, .65, 1)
    s.world.node_tree.nodes["Background"].inputs[1].default_value = .75
    return s

def edit(o, fn):
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); fn(); bpy.ops.object.mode_set(mode="OBJECT")

def bake(s, o, name, px, path):
    t1 = time.time()
    edit(o, lambda: (bpy.ops.mesh.quads_convert_to_tris(), bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0, scale_to_bounds=False),
                     bpy.ops.uv.select_all(action="SELECT"), bpy.ops.uv.average_islands_scale(),
                     bpy.ops.uv.pack_islands(rotate=True, shape_method="AABB", rotate_method="CARDINAL", margin_method="FRACTION", margin=2.5/px)))
    PH["uv"] = time.time() - t1
    img = bpy.data.images.new(name, px, px); img.colorspace_settings.name = "sRGB"
    for m in o.data.materials:
        t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = img; m.node_tree.nodes.active = t
    s.cycles.samples = 24; s.cycles.use_denoising = False
    s.render.bake.margin = 6; s.render.bake.margin_type = "EXTEND"
    bpy.ops.object.bake(type="EMIT")
    img.filepath_raw = path; img.file_format = "PNG"; img.save()
    m = bpy.data.materials.new(name); m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]; t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = img
    m.node_tree.links.new(t.outputs[0], p.inputs["Base Color"]); p.inputs["Roughness"].default_value = .9; p.inputs["Metallic"].default_value = 0
    o.data.materials.clear(); o.data.materials.append(m)
    o.data.polygons.foreach_set("material_index", [0]*len(o.data.polygons))

def drop_slivers(me):
    import bmesh; bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.calc_area() < 1e-7], context="FACES"); bm.to_mesh(me); bm.free()

def stage(s, lo, hi, draft):
    """Ground checker (one square = one tile), lights and an ortho camera."""
    me = bpy.data.meshes.new("ground"); z = min(lo.z, 0) - .002
    me.from_pydata([(x*6-3, y*6-3, z) for x, y in ((0,0),(1,0),(1,1),(0,1))], [], [(0,1,2,3)])
    g = bpy.data.objects.new("ground", me); bpy.context.collection.objects.link(g)
    m = bpy.data.materials.new("ground"); m.use_nodes = True; n, l = m.node_tree.nodes, m.node_tree.links
    tc = n.new("ShaderNodeTexCoord"); ad = n.new("ShaderNodeVectorMath"); ad.inputs[1].default_value = (.5, .5, .25)
    ck = n.new("ShaderNodeTexChecker"); ck.inputs["Scale"].default_value = 1
    ck.inputs[1].default_value = (.12,.12,.14,1); ck.inputs[2].default_value = (.17,.17,.2,1)
    l.new(tc.outputs["Object"], ad.inputs[0]); l.new(ad.outputs[0], ck.inputs[0]); l.new(ck.outputs[0], n["Principled BSDF"].inputs["Base Color"])
    me.materials.append(m)
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); sun.data.energy = 3.2; sun.data.color = (1, .87, .7); sun.data.angle = .15
    sun.rotation_euler = Euler((math.radians(48), 0, math.radians(20))); bpy.context.collection.objects.link(sun)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); cam.data.type = "ORTHO"; cam.data.clip_end = 100
    bpy.context.collection.objects.link(cam); s.camera = cam
    return cam, sun

def shoot(s, cam, sun, lo, hi, yaw, pitch, path, px, samples, fit=1.12, denoise=False):
    c = (lo + hi)/2; e = Euler((math.radians(90-pitch), 0, math.radians(yaw)))
    R = e.to_matrix(); cam.rotation_euler = e; cam.location = c + R @ Vector((0, 0, 20))
    sun.rotation_euler = Euler((math.radians(48), 0, math.radians(yaw-35)))
    inv = R.transposed(); cs = [inv @ (Vector((x, y, z)) - c) for x in (lo.x, hi.x) for y in (lo.y, hi.y) for z in (lo.z, hi.z)]
    cam.data.ortho_scale = 2*fit*max(max(abs(v.x), abs(v.y)) for v in cs)
    s.render.resolution_x = s.render.resolution_y = px; s.cycles.samples = samples; s.cycles.use_denoising = denoise
    s.render.filepath = path; bpy.ops.render.render(write_still=True)
