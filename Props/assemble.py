"""Blender: places generated prefabs the way the engine does (World3D::ModelMatrix) and renders the room, to test
snapping. blender -b --python assemble.py -- <out.png>"""
import bpy, sys, os, math, xml.etree.ElementTree as ET
from mathutils import Matrix, Vector, Euler
HERE = os.path.dirname(os.path.abspath(__file__)); BATTLER = os.path.normpath(HERE + "/../Projects/Battler"); K = 64*2**.5
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene
GL = Matrix(((1,0,0,0),(0,0,-1,0),(0,1,0,0),(0,0,0,1)))   # GL (y up) -> Blender
def put(name, tx, ty, turn=0, hinge=0, up=0):
    """Tile coordinates along the two iso axes; turn = Transform rotation in degrees."""
    ents = ET.parse(f"{BATTLER}/Prefabs/Props/{name}.xml").getroot().find("Entities"); gx, gy = (tx-ty)*64, (tx+ty)*32
    for e in ents:
        mc, t = e.find("ModelComponent"), e.find("TransformComponent"); lc = e.find("LightComponent")
        z = float(t.get("z", 0)) + up; x, y = float(t.get("x", 0)), float(t.get("y", 0))
        if e.find("ParentComponent") is not None:
            r = math.radians(turn); X, Y = x, y*2; x, y = X*math.cos(r)-Y*math.sin(r), (X*math.sin(r)+Y*math.cos(r))/2; z += float(ents[0].find("TransformComponent").get("z", 0))
        at = Vector((gx+x, z, 2*(gy+y)))
        if mc is not None:
            old = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f"{BATTLER}/{mc.get('model')}")
            M = GL @ Matrix.Translation(at) @ Matrix.Rotation(-math.radians(turn+hinge+float(mc.get("yaw"))), 4, "Y") @ Matrix.Scale(float(mc.get("scale")), 4) @ GL.inverted()
            for o in set(bpy.data.objects)-old:
                if o.parent is None: o.matrix_world = M @ o.matrix_world
        if lc is not None:
            l = bpy.data.objects.new("l", bpy.data.lights.new("l", "POINT")); l.data.energy = 3.5e5*float(lc.get("intensity")); l.data.color = (1, .6, .3); l.data.shadow_soft_size = 6
            l.location = GL @ (at + Vector((0, float(lc.get("height"))+8, 0))); s.collection.objects.link(l)
# Stone room, x 0..4, y 0..4; timber room to its right.
for x in range(4):
    for y in range(4): put("Floor_Stone", x+.5, y+.5); put("Floor_Wood", x+5.5, y+.5)
for i, n in enumerate(("Wall_Stone", "Window_Stone", "Wall_Stone", "Wall_Stone_End")): put(n, i+.5, 0)
for i, n in enumerate(("Wall_Stone", "Doorway_Stone", "Wall_Stone", "Wall_Stone_Broken")): put(n, 0, i+.5, -90)
put("Wall_Stone_Corner", 0, 0); put("Door_Wood", 0, 1.5+.39, -90, 40)
for i, n in enumerate(("Wall_Timber", "Doorway_Timber", "Wall_Timber", "Window_Timber")): put(n, i+5.5, 0)
put("Door_Wood", 6.5-.39, 0)
put("Bookcase", 7.5, 0); put("Table_Long", 7, 2); put("Bench", 7, 2.75); put("Chair", 5.7, 2, 90); put("Plates_Mugs", 7.2, 2, 0, 0, .45*K); put("Rug_Rect", 7, 3.4)
put("Torch_Wall", 2.5, .1, 0, 0, 1.0*K); put("Torch_Wall", 5.5, .1, 0, 0, 1.0*K); put("Brazier", 3.3, 1); put("Chest", 1, .6); put("Barrel_Stack", 3.4, 3.4); put("Crate_A", 2.3, .5)
for i in range(3): put("Wall_Stone_Short", i+.5, 4)
put("Cover_Low", 1.5, 2.5); put("Banner_Stand", .5, .55); put("Market_Stall", 2, 5.4); put("Training_Dummy", 5.5, 5)
me = bpy.data.meshes.new("g"); me.from_pydata([(-3e3,-3e3,-9.1),(3e3,-3e3,-9.1),(3e3,3e3,-9.1),(-3e3,3e3,-9.1)], [], [(0,1,2,3)]); g = bpy.data.objects.new("g", me); s.collection.objects.link(g)
m = bpy.data.materials.new("g"); m.use_nodes = True; m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.05,.05,.06,1); me.materials.append(m)
s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True; b = s.world.node_tree.nodes["Background"]; b.inputs[0].default_value = (.4,.5,.75,1); b.inputs[1].default_value = .55
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); cam.data.type = "ORTHO"; cam.data.clip_end = 9000; e = Euler((math.radians(60), 0, 0)); cam.rotation_euler = e   # engine: yaw 0, pitch 30
c = GL @ Vector(((4.5-2.4)*64, 40, (4.5+2.4)*64)); cam.location = c + e.to_matrix() @ Vector((0, 0, 3000)); cam.data.ortho_scale = 980; s.collection.objects.link(cam); s.camera = cam
s.render.engine = "CYCLES"; s.cycles.samples = 48; s.cycles.use_denoising = True; s.render.threads_mode = "FIXED"; s.render.threads = 10; s.render.resolution_x = 1500; s.render.resolution_y = 1050
s.view_settings.view_transform = "Standard"; s.render.filepath = sys.argv[-1]; bpy.ops.render.render(write_still=True)
