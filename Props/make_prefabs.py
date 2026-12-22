"""Writes Prefabs/Props/<Name>.xml for every exported prop, from out/meta."""
import json, os, glob
HERE = os.path.dirname(os.path.abspath(__file__)); BATTLER = os.path.normpath(HERE + "/../Projects/Battler")
SPEC = json.load(open(HERE + "/spec.json"))["props"]
TILE = 64 * 2 ** .5     # world units along a tile edge: the engine's model scale for 1 unit = 1 tile
WALK = {"Floor_Stone", "Floor_Wood", "Floor_Dirt", "Floor_Cobble", "Stairs_Stone", "Ledge_Stone"}
FLAT = {"Rug_Rect", "Rug_Round", "Spawn_Marker", "Bones", "Rubble", "Grass_Tuft"}
SMALL = {"Plates_Mugs", "Books_Pile", "Candles", "Candelabra", "Lantern", "Hanging_Sign", "Torch_Wall", "Chandelier"}
# Openings block at the jambs only: x ranges in tiles, over the prop's depth.
JAMBS = {"Doorway_Stone": .4, "Doorway_Timber": .4, "Archway": .37}
TRUNK = {"Tree_A": .18, "Tree_Dead": .18, "Lamp_Post": .15, "Signpost": .15, "Banner_Stand": .15, "Training_Dummy": .2}
CLOTH = {"Market_Stall": "Market_Stall_Awning", "Banner_Stand": "Banner_Stand_Cloth"}
LIGHT = {"Torch_Wall": (2.2, 420, 5), "Torch_Standing": (2.2, 420, 5), "Brazier": (2.4, 460, 9), "Candles": (1.0, 200, 2.5), "Candelabra": (1.3, 260, 2.5),
         "Chandelier": (2.0, 460, 0), "Lantern": (1.3, 260, 0), "Campfire": (2.4, 460, 9), "Lamp_Post": (2.0, 420, 0)}   # intensity, radius, fire size
f = lambda v: f"{v:.4f}".rstrip("0").rstrip(".") if abs(v) > 5e-5 else "0"

def ground(x, y):
    """Prop space (Blender x, y; tiles) to the prefab's ground plane at yaw 45."""
    gz = -y
    return (x - gz) * 64, (x + gz) * 32

def collider(x0, x1, y0, y1, top):
    p = [ground(x, y) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    xs, ys = [q[0] for q in p], [q[1] for q in p]
    return (f'            <ColliderComponent width="{f(max(xs)-min(xs))}" height="{f(max(ys)-min(ys))}" offsetX="{f((max(xs)+min(xs))/2)}" offsetY="{f((max(ys)+min(ys))/2)}" '
            f'isTrigger="false" points="{" ".join(f(a)+","+f(b) for a, b in p)}" top="{f(top*TILE)}"/>\n')

def entity(i, name, body, parent=False, at=(0, 0, 0)):
    x, y = ground(at[0], at[1]); z = at[2] * TILE
    return (f'        <Entity id="{i}">\n{body}            <LayerComponent name="entity"/>\n            <NameComponent name="{name}"/>\n'
            + ('            <ParentComponent target="0"/>\n' if parent else "")
            + f'            <TransformComponent x="{f(x)}" y="{f(y)}"' + (f' z="{f(z)}"' if abs(z) > 1e-6 else "") + '/>\n        </Entity>\n')

def model(n, walk=False):
    return f'            <ModelComponent model="Models/Props/{SPEC[n]["category"]}/{n}.glb" scale="{f(TILE)}" yaw="45" centered="false"{" walkable=" + chr(34) + "true" + chr(34) if walk else ""}/>\n'

os.makedirs(BATTLER + "/Prefabs/Props", exist_ok=True); count = 0
for path in sorted(glob.glob(HERE + "/out/meta/*.json")):
    m = json.load(open(path)); n = m["name"]
    if n in CLOTH.values(): continue
    lo, hi = m["min"], m["max"]; extra = []; root = ""
    if n in JAMBS:
        half = JAMBS[n]
        root += collider(-.5, -half, -.1, .1, hi[2])
        extra.append(entity(1, "Jamb", collider(half, .5, -.1, .1, hi[2]), True))
    elif n in TRUNK: root += collider(-TRUNK[n], TRUNK[n], -TRUNK[n], TRUNK[n], hi[2])
    elif n not in WALK | FLAT | SMALL: root += collider(lo[0], hi[0], lo[1], hi[1], hi[2])
    if n in LIGHT:
        power, radius, fire = LIGHT[n]; at = m["empties"]["Flame"]
        light = lambda h: f'            <LightComponent color="#FF9A4AFF" intensity="{power}" radius="{radius}" height="{f(h)}" flicker="{.5 if fire > 2.5 else .15}" vision="false"/>\n'
        # A light isn't shadowed by its own entity's model, so it rides on the root; the wall
        # torch's goes on the flame, clear of the wall the root touches.
        body = light(0) if n == "Torch_Wall" else ""
        if n != "Torch_Wall": root += light(at[2] * TILE)
        if fire:
            body = f'            <CircleComponent radius="{fire}"/>\n' + body + ('            <MaterialComponent padding="194" enabled="true">\n                <Layer material="Fire" enabled="true">\n'
                '                    <Uniform name="uGlowColor" type="vec3" value="1.000000 0.326493 0.050000"/>\n                    <Uniform name="uIntensity" type="float" value="1.800000"/>\n'
                f'                    <Uniform name="uGlowRadius" type="float" value="{fire:.6f}"/>\n                    <Uniform name="uInteriorFade" type="float" value="15.150000"/>\n                </Layer>\n            </MaterialComponent>\n')
        if body: extra.append(entity(1, "Flame", body, True, at))
    if n in CLOTH: extra.append(entity(1, "Cloth", model(CLOTH[n]), True))
    z = -SPEC[n]["size"][2] if n.startswith("Floor_") else 0   # floors sink so their top is the ground
    xml = "<Prefab>\n    <Entities>\n" + entity(0, n, root + model(n, n in WALK), at=(0, 0, z)) + "".join(extra) + "    </Entities>\n</Prefab>\n"
    open(f"{BATTLER}/Prefabs/Props/{n}.xml", "w", newline="\n").write(xml); count += 1
print(count, "prefabs")
