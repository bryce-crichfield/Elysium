# Battler Prop List — Initial Deliverables

The first kit of reusable props for building Town and Battle levels. Each entry is one deliverable: a `.glb` plus its textures, ready to wrap in a prefab.

## Global spec (applies to every prop)

**Style**
- Stylized low-poly dark fantasy, readable from a fixed isometric camera at ~45° yaw.
- Silhouettes and top surfaces carry the read. Detail on undersides and backs is wasted.
- Chunky proportions and slightly oversized handles, rims and trim. Avoid thin parts that alias at game zoom.
- The world is lit warm by torches with cool ambient light. Albedo should be mid-value; don't bake in dark shadows.

**Units and grid**
- 1 unit = 1 tile. A tile is a 1×1 square footprint (it renders as the 128×64 iso diamond).
- Wall height is 2 units. Door openings are 1 unit wide by 1.5 high.
- Model **origin at the bottom center of the footprint**, with the floor at height 0.
- Up axis and forward axis match `Models/stone_pillar.glb`: 1×1 footprint, 3.175 tall, origin at the base. Front faces the camera at yaw 0.
- Edge pieces (walls, doors, windows, fences) sit **on the tile edge**: centered on the edge, thickness ≤ 0.2, running the full 1 unit.
- Existing `Wall.glb` and `Floor.glb` use an odd scale (prefab `scale="30.17"`). New props follow this spec, and we normalize the old ones later.

**Budget and format**
- glTF binary (`.glb`) with embedded or sibling PNG textures.
- Small props: ≤ 500 tris. Large props: ≤ 1500 tris. Modular structure pieces: ≤ 800 tris.
- One material per prop where possible, using a 256² or 512² albedo texture.
- Normal maps only if cheap. No PBR maps beyond albedo plus optional normal.
- Triangulated, applied transforms, no unused nodes, no animation unless the entry says so.
- Name meshes after the file. Files go in `Models/Props/<Category>/<Name>.glb`.

**Every deliverable includes**
- The `.glb` and its textures.
- A 1-paragraph note: tri count, footprint in tiles, height, and any deviation from this spec.
- A preview render from the game angle (iso, yaw 45°, pitch ~35°).

**Variants:** `_A`, `_B` suffixes for alternate meshes, e.g. `Barrel_A`, `Barrel_B`. Tints happen in-engine through `ModelComponent tint`, so color variants aren't separate files.

## Priority

- **P0:** needed to build a convincing room. Do these first.
- **P1:** dresses a level.
- **P2:** nice to have.

## 1. Structure (modular kit)

All structure pieces snap to the tile grid. Two material sets: **Stone** (dungeon/battle) and **Timber** (town: plaster and timber framing).

| Name | P | Footprint | Notes |
|---|---|---|---|
| `Floor_Stone` | P0 | 1×1, 0.1 thick | Flagstones, 2–4 slabs per tile, seamless when tiled. |
| `Floor_Wood` | P0 | 1×1, 0.1 thick | Planks running one direction, seamless. |
| `Floor_Dirt` | P1 | 1×1, 0.05 thick | Packed earth, a little uneven on top. |
| `Floor_Cobble` | P1 | 1×1, 0.1 thick | Town street. |
| `Wall_Stone` | P0 | 1 edge, 2 tall | Plain segment, seamless side to side. |
| `Wall_Stone_Short` | P1 | 1 edge, 0.75 tall | Cutaway wall for camera-facing sides, so walls don't hide units. |
| `Wall_Stone_Corner` | P0 | 0.2×0.2 post, 2 tall | Caps the joint where two walls meet at 90°. |
| `Wall_Stone_End` | P1 | 1 edge | Finished end, for a wall that stops mid-room. |
| `Wall_Stone_Broken` | P1 | 1 edge, ≤ 2 tall | Ruined, jagged top, rubble at the base. |
| `Wall_Timber` | P0 | 1 edge, 2 tall | Plaster panels with dark beams. |
| `Wall_Timber_Short` | P1 | 1 edge, 0.75 tall | Cutaway version. |
| `Doorway_Stone` | P0 | 1 edge, 2 tall | Wall segment with an arched opening, 1×1.5 opening rule relaxed to fit the arch. No door leaf. |
| `Doorway_Timber` | P0 | 1 edge, 2 tall | Square opening with a lintel beam. |
| `Door_Wood` | P0 | Fits the doorway | Separate leaf, **hinge at origin** so it can rotate open. Iron bands and ring handle. |
| `Door_Iron` | P2 | Fits the doorway | Portcullis-style bars, the same hinge rule. |
| `Window_Stone` | P1 | 1 edge, 2 tall | Wall segment with a narrow arrow-slit or small arched window. |
| `Window_Timber` | P1 | 1 edge, 2 tall | Wall segment with a shuttered window, the shutters part of the mesh. |
| `Archway` | P1 | 1 edge, 2 tall | Freestanding arch, no wall infill. Room-to-room entry. |
| `Pillar_Stone` | P1 | 0.5×0.5, 2 tall | Square pillar with base and capital. Replaces `stone_pillar.glb`. |
| `Stairs_Stone` | P1 | 1×1, rises 0.5 | 4 steps. Replaces `Stairs.glb`. |
| `Ledge_Stone` | P2 | 1×1, 0.5 tall | Raised platform block for height variety. |
| `Fence_Wood` | P1 | 1 edge, 0.6 tall | Town fence, posts at both ends. |
| `Railing_Stone` | P2 | 1 edge, 0.6 tall | Balustrade for ledges. |

## 2. Furniture

| Name | P | Footprint | Notes |
|---|---|---|---|
| `Table_Long` | P0 | 2×1, 0.45 tall | Heavy plank table, trestle legs. |
| `Table_Round` | P1 | 1×1, 0.45 tall | Tavern table. |
| `Chair` | P0 | 0.4×0.4, 0.55 tall | Simple wooden chair, back on one side. |
| `Bench` | P0 | 2×0.4, 0.25 tall | Pairs with `Table_Long`. |
| `Stool` | P1 | 0.3×0.3, 0.25 tall | Three legs. |
| `Bed` | P1 | 1×2, 0.35 tall | Wood frame, blanket and pillow. |
| `Shelf` | P1 | 1 edge, 1.2 tall | Against a wall. Fill with a few books and jars in the mesh. |
| `Bookcase` | P2 | 1 edge, 1.6 tall | Full of books, a couple leaning. |
| `Cabinet` | P2 | 1 edge, 1 tall | Closed doors. |
| `Counter` | P1 | 2×0.5, 0.5 tall | Shop or tavern bar. |
| `Throne` | P2 | 1×1, 1 tall | Boss room centerpiece. |
| `Rug_Rect` | P1 | 2×1, flat | Woven, decal-thin (≤ 0.02). |
| `Rug_Round` | P2 | 1×1, flat | Same. |

## 3. Containers and clutter

| Name | P | Footprint | Notes |
|---|---|---|---|
| `Barrel_A` | P0 | 0.4 dia, 0.55 tall | Upright, iron hoops. |
| `Barrel_B` | P1 | 0.55×0.4, lying | Lying on its side, wedged. |
| `Barrel_Stack` | P1 | 1×1 | Three barrels, two down and one on top. |
| `Crate_A` | P0 | 0.45 cube | Plank crate. |
| `Crate_B` | P1 | 0.35 cube | Smaller, a lid ajar. |
| `Crate_Stack` | P1 | 1×1 | Mixed crates stacked. |
| `Chest` | P0 | 0.5×0.35, 0.35 tall | Treasure chest, closed. Lid as a separate node pivoting at the hinge. |
| `Sack` | P1 | 0.3×0.3, 0.3 tall | Grain sack, tied top. |
| `Sack_Pile` | P2 | 1×1 | Several sacks. |
| `Pot_Clay` | P1 | 0.25 dia, 0.3 tall | Breakable-looking. |
| `Bucket` | P2 | 0.2 dia, 0.2 tall | Wood and iron. |
| `Rubble` | P1 | 1×1, ≤ 0.2 tall | Scatter of broken stone. |
| `Bones` | P2 | 1×1, flat | Skull and scattered bones. |
| `Books_Pile` | P2 | 0.3×0.3 | Stack for tables and floors. |
| `Plates_Mugs` | P2 | 0.4×0.3 | Table dressing. |

## 4. Lighting props

These get a `LightComponent` in their prefab (see `Prefabs/Torch.xml`). Mark the flame position with an empty node named `Flame` so the prefab can put the light and fire material there.

| Name | P | Footprint | Notes |
|---|---|---|---|
| `Torch_Wall` | P0 | Wall-mounted | Iron sconce and torch. Origin at the wall face, at the base of the bracket. |
| `Torch_Standing` | P1 | 0.3×0.3, 1.2 tall | Floor tripod or post. |
| `Brazier` | P0 | 0.5 dia, 0.7 tall | Iron bowl on legs, coals in it. |
| `Candles` | P1 | 0.2×0.2 | Cluster of 3, melted wax. |
| `Candelabra` | P2 | 0.3×0.3, 0.6 tall | Table or floor. |
| `Chandelier` | P2 | 1×1 | Hangs from the origin, which is at the top. |
| `Lantern` | P2 | 0.15×0.15, 0.3 tall | Hangs or sits. |
| `Campfire` | P1 | 1×1, 0.3 tall | Ring of stones, logs. |

## 5. Outdoor and town

| Name | P | Footprint | Notes |
|---|---|---|---|
| `Tree_A` | P1 | 1×1, 3 tall | Stylized deciduous. Canopy readable but not huge, so it doesn't hide tiles. |
| `Tree_Dead` | P1 | 1×1, 2.5 tall | Bare, twisted. Battle maps. |
| `Bush` | P1 | 0.6 dia, 0.5 tall | |
| `Rock_A` / `Rock_B` | P1 | 1×1 / 0.5×0.5 | Boulders. Blocking cover. |
| `Grass_Tuft` | P2 | 0.3×0.3 | Cards or low poly. Scatter. |
| `Well` | P1 | 1×1, 1.5 tall | Stone ring, wooden roof and crank. |
| `Cart` | P2 | 2×1, 0.8 tall | Wooden hand cart. |
| `Market_Stall` | P1 | 2×1, 2 tall | Counter plus cloth awning. Awning tinted in-engine. |
| `Signpost` | P1 | 0.3×0.3, 1.5 tall | Two arrow boards. |
| `Hanging_Sign` | P2 | Wall-mounted | Shop sign on a bracket. |
| `Lamp_Post` | P2 | 0.3×0.3, 2 tall | Town street lamp, with a `Flame` node. |
| `Hay_Bale` | P2 | 1×0.5, 0.4 tall | |
| `Gravestone` | P2 | 0.4×0.2, 0.6 tall | |

## 6. Gameplay props

Props with a gameplay role in Battler. Geometry only; behavior lives in prefabs and Lua.

| Name | P | Footprint | Notes |
|---|---|---|---|
| `Cover_Low` | P0 | 1 edge, 0.6 tall | Sandbag or rubble wall a unit can stand behind. |
| `Cover_High` | P1 | 1 edge, 1.4 tall | Stacked crates or a broken wall. |
| `Portal_Frame` | P1 | 1 edge, 2.5 tall | Stone ring for `Prefabs/Portal.xml`. Leave the inside open for the existing material. |
| `Banner_Stand` | P1 | 0.3×0.3, 2 tall | Pole and cloth. Cloth tinted per team. |
| `Spawn_Marker` | P2 | 1×1, flat | Carved floor sigil. |
| `Altar` | P2 | 1×1, 0.8 tall | Shrine or objective. |
| `Weapon_Rack` | P2 | 1 edge, 1.2 tall | Swords and spears. |
| `Training_Dummy` | P2 | 0.4×0.4, 1.5 tall | Town practice target. |

## Totals

- **P0: 20 pieces.** Enough to build one interior room (stone or timber) and one battle map with cover.
- **P1:** about 40 more. **P2:** about 30 more.

## Acceptance checklist (per prop)

- [ ] Opens in the editor and sits on the grid at scale 1 with no offset fixes.
- [ ] Origin, up and forward match the global spec.
- [ ] Tri count and texture size are within budget.
- [ ] Readable at game zoom from all four iso facings.
- [ ] A prefab `Prefabs/Props/<Name>.xml` wraps it. Lights get a `LightComponent`. Blocking props get a collider.
