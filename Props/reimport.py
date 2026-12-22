"""Blender: re-imports exported GLBs into a clean scene and renders sheets of them at one shared scale.
blender -b --python reimport.py -- <out.png> <yaw> Name,Name,...   (rows of 5, tile checker underneath)"""
import bpy, sys, json, math, os
from mathutils import Vector, Euler
HERE = os.path.dirname(os.path.abspath(__file__)); BATTLER = os.path.normpath(HERE + "/../Projects/Battler")
out, yaw, names = sys.argv[sys.argv.index("--")+1:][:3]; yaw = float(yaw); names = names.split(",")
spec = json.load(open(HERE + "/spec.json"))["props"]
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene
right = Vector((math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0)); back = Vector((-right.y, right.x, 0))
cols = 5; rows = -(-len(names)//cols); gap = 2.6; deep = 4.2
for i, n in enumerate(names):
    old = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f"{BATTLER}/Models/Props/{spec[n]['category']}/{n}.glb")
    at = right*((i % cols)-(cols-1)/2)*gap - back*((i//cols)-(rows-1)/2)*deep
    if n == "Chandelier": at.z += 1.2
    for o in set(bpy.data.objects)-old:
        if o.parent is None: o.location += at
me = bpy.data.meshes.new("g"); me.from_pydata([(-40,-40,-.003),(40,-40,-.003),(40,40,-.003),(-40,40,-.003)], [], [(0,1,2,3)])
g = bpy.data.objects.new("g", me); s.collection.objects.link(g); m = bpy.data.materials.new("g"); m.use_nodes = True; m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.13,.13,.15,1); me.materials.append(m)
s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True; bg = s.world.node_tree.nodes["Background"]; bg.inputs[0].default_value = (.42,.5,.65,1); bg.inputs[1].default_value = .75
sun = bpy.data.objects.new("s", bpy.data.lights.new("s", "SUN")); sun.data.energy = 3.2; sun.data.color = (1,.87,.7); sun.data.angle = .1; sun.rotation_euler = Euler((math.radians(48),0,math.radians(yaw-35))); s.collection.objects.link(sun)
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); cam.data.type = "ORTHO"; e = Euler((math.radians(55),0,math.radians(yaw))); cam.rotation_euler = e
cam.location = Vector((0,0,.8)) + e.to_matrix() @ Vector((0,0,40)); cam.data.clip_end = 200; s.collection.objects.link(cam); s.camera = cam
W = cols*gap; H = rows*deep*math.sin(math.radians(35)) + 1.2; s.render.resolution_x = 1300; s.render.resolution_y = int(1300*H/W); cam.data.ortho_scale = max(W, H)
s.render.engine = "CYCLES"; s.cycles.samples = 24; s.cycles.use_denoising = True; s.render.threads_mode = "FIXED"; s.render.threads = 4
s.view_settings.view_transform = "Standard"; s.render.filepath = out; bpy.ops.render.render(write_still=True)
