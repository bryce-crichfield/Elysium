# Battler props

83 models (53805 tris). Previews: `out/previews`.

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
| Floor_Stone | P0 | 158 | 1.00 x 1.00 | 0.10 | 512 |  |
| Floor_Wood | P0 | 450 | 1.00 x 1.00 | 0.11 | 512 |  |
| Floor_Dirt | P1 | 460 | 1.00 x 1.00 | 0.06 | 512 | bumps and pebbles rise ~0.015 above the 0.05 slab |
| Floor_Cobble | P1 | 798 | 1.00 x 1.00 | 0.10 | 512 |  |
| Wall_Stone | P0 | 564 | 1.00 x 0.20 | 2.00 | 512 |  |
| Wall_Stone_Short | P1 | 276 | 1.00 x 0.20 | 0.75 | 512 |  |
| Wall_Stone_Corner | P0 | 352 | 0.24 x 0.24 | 2.02 | 256 | 0.24 square, 2.02 tall, to cover the joint |
| Wall_Stone_End | P1 | 544 | 1.00 x 0.20 | 2.00 | 512 |  |
| Wall_Stone_Broken | P1 | 638 | 1.00 x 0.59 | 1.84 | 512 |  |
| Wall_Timber | P0 | 400 | 1.00 x 0.21 | 2.00 | 512 |  |
| Wall_Timber_Short | P1 | 344 | 1.00 x 0.20 | 0.75 | 512 |  |
| Doorway_Stone | P0 | 704 | 1.00 x 0.20 | 2.00 | 512 | opening 0.8 wide |
| Doorway_Timber | P0 | 432 | 1.00 x 0.21 | 2.00 | 512 | opening 0.8 wide |
| Door_Wood | P0 | 704 | 0.78 x 0.12 | 1.48 | 512 |  |
| Door_Iron | P2 | 732 | 0.78 x 0.12 | 1.48 | 256 |  |
| Window_Stone | P1 | 758 | 1.00 x 0.22 | 2.00 | 512 |  |
| Window_Timber | P1 | 628 | 1.00 x 0.22 | 2.00 | 512 |  |
| Archway | P1 | 652 | 1.00 x 0.20 | 2.00 | 512 |  |
| Pillar_Stone | P1 | 536 | 0.50 x 0.50 | 2.00 | 512 |  |
| Stairs_Stone | P1 | 484 | 1.00 x 1.00 | 0.50 | 512 |  |
| Ledge_Stone | P2 | 502 | 1.00 x 1.00 | 0.50 | 512 |  |
| Fence_Wood | P1 | 280 | 1.00 x 0.16 | 0.60 | 256 |  |
| Railing_Stone | P2 | 514 | 1.00 x 0.20 | 0.60 | 256 |  |
| Table_Long | P0 | 768 | 1.94 x 0.90 | 0.45 | 512 |  |
| Table_Round | P1 | 452 | 0.92 x 0.92 | 0.45 | 512 |  |
| Chair | P0 | 488 | 0.40 x 0.40 | 0.55 | 256 |  |
| Bench | P0 | 356 | 1.89 x 0.36 | 0.25 | 256 |  |
| Stool | P1 | 282 | 0.30 x 0.30 | 0.25 | 256 |  |
| Bed | P1 | 1168 | 1.00 x 1.98 | 0.50 | 512 | 0.5 tall at the headboard, mattress ~0.35 |
| Shelf | P1 | 1180 | 1.00 x 0.30 | 1.20 | 512 |  |
| Bookcase | P2 | 1446 | 1.00 x 0.30 | 1.60 | 512 |  |
| Cabinet | P2 | 1192 | 1.00 x 0.35 | 1.00 | 512 |  |
| Counter | P1 | 1476 | 2.00 x 0.49 | 0.50 | 512 |  |
| Throne | P2 | 1076 | 0.98 x 0.97 | 1.00 | 512 |  |
| Rug_Rect | P1 | 484 | 2.00 x 1.00 | 0.02 | 512 |  |
| Rug_Round | P2 | 318 | 1.00 x 1.00 | 0.02 | 512 |  |
| Barrel_A | P0 | 490 | 0.40 x 0.40 | 0.55 | 256 |  |
| Barrel_B | P1 | 500 | 0.55 x 0.47 | 0.40 | 256 |  |
| Barrel_Stack | P1 | 1476 | 0.98 x 0.65 | 0.81 | 512 |  |
| Crate_A | P0 | 314 | 0.46 x 0.46 | 0.45 | 256 |  |
| Crate_B | P1 | 418 | 0.37 x 0.37 | 0.41 | 256 |  |
| Crate_Stack | P1 | 1208 | 0.98 x 0.96 | 0.88 | 512 |  |
| Chest | P0 | 418 | 0.51 x 0.35 | 0.35 | 256 |  |
| Sack | P1 | 316 | 0.31 x 0.30 | 0.31 | 256 |  |
| Sack_Pile | P2 | 1096 | 0.96 x 0.97 | 0.58 | 512 |  |
| Pot_Clay | P1 | 434 | 0.26 x 0.25 | 0.30 | 256 |  |
| Bucket | P2 | 298 | 0.23 x 0.20 | 0.27 | 256 |  |
| Rubble | P1 | 464 | 0.89 x 0.89 | 0.18 | 256 |  |
| Bones | P2 | 491 | 0.82 x 0.82 | 0.20 | 256 |  |
| Books_Pile | P2 | 300 | 0.29 x 0.23 | 0.23 | 256 |  |
| Plates_Mugs | P2 | 496 | 0.37 x 0.26 | 0.13 | 256 |  |
| Torch_Wall | P0 | 426 | 0.19 x 0.40 | 0.63 | 256 |  |
| Torch_Standing | P1 | 428 | 0.30 x 0.30 | 1.20 | 256 |  |
| Brazier | P0 | 492 | 0.50 x 0.50 | 0.70 | 256 |  |
| Candles | P1 | 454 | 0.18 x 0.17 | 0.22 | 256 |  |
| Candelabra | P2 | 485 | 0.30 x 0.29 | 0.57 | 256 |  |
| Chandelier | P2 | 1468 | 0.94 x 0.94 | 0.91 | 512 |  |
| Lantern | P2 | 280 | 0.15 x 0.15 | 0.30 | 256 |  |
| Campfire | P1 | 1496 | 0.96 x 0.97 | 0.28 | 512 |  |
| Tree_A | P1 | 1058 | 1.38 x 1.28 | 3.00 | 512 | canopy overhangs the tile by 0.2 |
| Tree_Dead | P1 | 1034 | 1.36 x 1.36 | 2.50 | 512 | branches overhang the tile by 0.2 |
| Bush | P1 | 440 | 0.60 x 0.60 | 0.50 | 256 |  |
| Rock_A | P1 | 286 | 0.92 x 0.90 | 0.77 | 256 |  |
| Rock_B | P1 | 228 | 0.47 x 0.47 | 0.39 | 256 |  |
| Grass_Tuft | P2 | 198 | 0.30 x 0.30 | 0.25 | 256 |  |
| Well | P1 | 1310 | 1.00 x 0.90 | 1.51 | 512 |  |
| Cart | P2 | 1404 | 1.96 x 1.00 | 0.69 | 512 |  |
| Market_Stall | P1 | 1353 | 1.97 x 0.97 | 1.93 | 512 | cloth is Market_Stall_Awning.glb |
| Market_Stall_Awning | P1 | 404 | 1.97 x 0.97 | 0.70 | 512 | cloth only |
| Signpost | P1 | 436 | 0.85 x 0.24 | 1.50 | 256 | boards span 0.85 |
| Hanging_Sign | P2 | 494 | 0.13 x 0.70 | 0.70 | 256 | open at the back (wall side) |
| Lamp_Post | P2 | 379 | 0.37 x 0.37 | 2.00 | 256 |  |
| Hay_Bale | P2 | 450 | 1.00 x 0.50 | 0.40 | 256 |  |
| Gravestone | P2 | 448 | 0.40 x 0.20 | 0.60 | 256 |  |
| Cover_Low | P0 | 1452 | 1.00 x 0.40 | 0.60 | 512 |  |
| Cover_High | P1 | 1046 | 0.99 x 0.50 | 1.40 | 512 |  |
| Portal_Frame | P1 | 1300 | 1.80 x 0.40 | 2.50 | 512 | 1.8 wide, not 1 edge |
| Banner_Stand | P1 | 270 | 0.60 x 0.30 | 2.00 | 256 | cloth is Banner_Stand_Cloth.glb |
| Banner_Stand_Cloth | P1 | 268 | 0.46 x 0.09 | 1.19 | 256 | cloth only |
| Spawn_Marker | P2 | 460 | 1.00 x 1.00 | 0.04 | 512 |  |
| Altar | P2 | 1085 | 1.00 x 0.90 | 0.79 | 512 |  |
| Weapon_Rack | P2 | 668 | 0.99 x 0.40 | 1.20 | 512 |  |
| Training_Dummy | P2 | 490 | 0.80 x 0.40 | 1.50 | 256 | arms span 0.8 |

**Assumptions**
- GLB is the game-ready format (the prop list asks for it and the engine loads it); an OBJ/MTL set is exported from the same meshes.
- Textures are procedural and baked: no third-party sources or licenses.
- Door openings are 0.8 x 1.5: a 1-unit opening can't fit in a 1-unit segment with jambs.
- ModelComponent tint colors the whole model, so tintable cloth (Banner_Stand, Market_Stall) ships as a second GLB.
- Portal_Frame is 1.8 wide, not 1 edge: a 2.5-tall ring with a usable hole can't be 1 wide. It overhangs each neighboring tile by 0.4.
- Engine scale is world units per model unit: a tile edge is 64*sqrt(2)=90.51, so prefabs use scale 90.51 and centered=false.
