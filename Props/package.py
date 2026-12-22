"""Writes README.md and battler_props.zip from the built props."""
import json, os, zipfile, glob
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__)); os.chdir(HERE); MODELS = "../Projects/Battler/Models/Props"; PRE = "../Projects/Battler/Prefabs/Props"
spec = json.load(open("spec.json")); props = spec["props"]; meta = {n: json.load(open(f"out/meta/{n}.json")) for n in props}
DEV = {"Portal_Frame": "1.8 wide, not 1 edge", "Doorway_Stone": "opening 0.8 wide", "Doorway_Timber": "opening 0.8 wide", "Bed": "0.5 tall at the headboard, mattress ~0.35",
 "Wall_Stone_Corner": "0.24 square, 2.02 tall, to cover the joint", "Banner_Stand": "cloth is Banner_Stand_Cloth.glb", "Market_Stall": "cloth is Market_Stall_Awning.glb",
 "Tree_A": "canopy overhangs the tile by 0.2", "Tree_Dead": "branches overhang the tile by 0.2", "Hanging_Sign": "open at the back (wall side)", "Training_Dummy": "arms span 0.8",
 "Floor_Dirt": "bumps and pebbles rise ~0.015 above the 0.05 slab", "Signpost": "boards span 0.85", "Banner_Stand_Cloth": "cloth only", "Market_Stall_Awning": "cloth only"}
rows = []
for n, s in props.items():
    m = meta[n]; d = [h-l for l, h in zip(m["min"], m["max"])]
    rows.append(f"| {n} | P{s['priority']} | {m['tris']} | {d[0]:.2f} x {d[1]:.2f} | {d[2]:.2f} | {s['tex']} | {DEV.get(n, '')} |")
readme = f"""# Battler props

{len(props)} models ({sum(m['tris'] for m in meta.values())} tris). Previews: `out/previews`.

- **Scale:** 1 unit = 1 tile. In the engine a tile edge is 90.51 world units, so prefabs use `scale="90.5097"`.
- **Axes:** Y up, front +Z. Origin at the bottom center of the footprint, except where noted below.
- **Material:** one per prop, named after it. Base color (`map_Kd`) only: no normal, roughness or metallic.
- **Textures:** procedural, baked by `build.py`. No third-party sources or licenses.

**Placement**
- Prefabs set `centered="false"`; the default would recenter doors, wall pieces and the chandelier.
- Floors sit with their top at height 0.
- Doors hinge at the origin: place them 0.39 tiles left of the doorway's center.
- Shelf, Bookcase and Cabinet share the wall's origin; their back touches the wall face.
- Torch_Wall and Hanging_Sign: origin on the wall face. Chandelier: origin at the top.
- Floor tiles line up when they share one rotation. Floor_Dirt may be rotated freely, which hides its repeat.
- Tint colors a whole model, so banner and awning cloth are separate models (the prefab's `Cloth` entity).

**Rebuild** (Blender 5.0, Python with Pillow and NumPy)

    python run.py all --jobs 5 --threads 3   # or a category, or Name,Name; --draft for a quick look
    python make_prefabs.py                   # overwrites Prefabs/Props
    python validate.py
    python package.py

`props/*.py` holds the models, `materials.py` the textures, `make_spec.py` the sizes and budgets.

**Characters** (`characters/`, not in the zip)

| Character | Skeleton and clips |
|---|---|
| HeroKnight, SkeletonWarrior | Knight |
| HeroArcher, SkeletonArcher | Archer |
| FleshGolem | Hulk |
| HeroWizard, Warlock | Vampire |

- Output: `Models/Characters/<Name>/` with `.mesh`, `.skel` and one `_tex.png`.
- Clips set every bone's translation, so a character must use an exact copy of its clips' skeleton. Model around that T-pose.
- **Making a new one: read `characters/GUIDE.md` first.**
- `rig.py` has the modelling helpers. A new character is one `characters/<name>.py` with a `@character(...)` function.

      python characters/run_char.py HeroKnight --view turn,poses   # --draft skips the bake and export
      python characters/check_char.py HeroKnight:Knight:9000:Knight   # name:clips:max tris:skeleton

| Prop | P | Tris | Footprint (tiles) | Height | Texture | Deviation or note |
|---|---|---|---|---|---|---|
""" + "\n".join(rows) + "\n\n**Assumptions**\n" + "\n".join("- " + a for a in spec["global"]["assumptions"]) + "\n"
open("README.md", "w", encoding="utf-8", newline="\n").write(readme)
w, cols = 200, 12; r = -(-len(props)//cols); im = Image.new("RGB", (w*cols, (w+14)*r), (20, 20, 24)); d = ImageDraw.Draw(im)
for i, n in enumerate(props):
    x, y = i % cols*w, i//cols*(w+14); im.paste(Image.open(f"out/previews/{n}.png").convert("RGB").resize((w, w)), (x, y+14)); d.text((x+4, y+1), n, fill=(255, 255, 255))
im.save("out/preview.png")
with zipfile.ZipFile("battler_props.zip", "w", zipfile.ZIP_DEFLATED) as z:
    add = lambda f, a: z.write(f, "battler_props/" + a)
    add("README.md", "README.md"); add("out/preview.png", "preview.png")
    for n, s in props.items():
        add(f"out/obj/{n}.obj", f"{n}.obj"); add(f"out/obj/{n}.mtl", f"{n}.mtl"); add(f"out/textures/{n}.png", f"textures/{n}.png")
        add(f"out/previews/{n}.png", f"previews/{n}.png"); add(f"{MODELS}/{s['category']}/{n}.glb", f"glb/{s['category']}/{n}.glb")
    for f in glob.glob(PRE + "/*.xml"): add(f, "prefabs/" + os.path.basename(f))
print(len(zipfile.ZipFile("battler_props.zip").namelist()), "files,", os.path.getsize("battler_props.zip")//2**20, "MB")
