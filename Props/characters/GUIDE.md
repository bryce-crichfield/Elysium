# Character guide

For whoever models a new Battler character, person or agent. The result is a `.mesh`, `.skel` and `_tex.png` that plays existing clips.

**Look:** stylized dark fantasy, chunky, low-poly, torch-lit. Seen from yaw -45, 45, 135 and 225 at pitch 30, about 290 px tall. Match `../out/characters.png` and the props in `../out/preview.png`.

## Setup

Read `rig.py` (helpers), `../kit.py` (primitives), `NAMES`/`LOOK` in `../materials.py`, and a finished character: `heroknight.py` for armor, `herowizard.py` for cloth.

Write one file, `characters/<name in lower case>.py`: `from rig import *` and one `@character(...)` function. Don't change the kit or shared materials for one character; the props use them too.

| Skeleton and clips | Suits |
|---|---|
| Knight | sword and shield (`Sword_joint`, `Shield_joint`) |
| Archer | bow in the left hand |
| Vampire | casters |
| Hulk | big, unarmed, always crouched; very long fingers |

Run from `Props`:

    python characters/run_char.py <Name> --draft --view turn,poses --out <scratch>      # quick look
    python characters/run_char.py <Name> --view turn,poses,head,game --out <scratch>    # bakes and overwrites Models/Characters/<Name>/
    python characters/check_char.py <Name>:<Clips>:9000:<Skel>                          # after a full build

## Rules

**Skeleton**
- Never change it. Clips overwrite every bone's position, so its proportions are fixed. Stylize with volume: head, hands, boots, shoulders, gear.
- Model in the T-pose and place parts with `b.at("Bone")`, not guessed coordinates. Blender axes: Z up, faces -Y, left is +X.
- Before attaching anything to a special bone, check that a clip moves it. The Archer's `arrow` and `Left_arch2` (string) never move, so the arrow is fixed to `RightHand`.

**Weights**
- Hard parts (plates, helmets, bones, weapons) follow one bone (`bone=`) and never cross a joint.
- Soft parts (cloth, skin, sleeves) list every bone they span (`bones=`), with a ring at each bend.
- Overlap parts at every joint so nothing opens in any clip.
- Layers that lie on each other (mantle on sleeve, panel on robe) share weights and sit 1-1.5 cm apart.

**Cloth below the hips**
- End it around the knee, weighted to Hips and UpLeg. A floor-length robe failed: shins came through it in most of the run, whatever the weights.
- A hanging panel keeps the same weights across its width, or it balloons in a wide stance.

**Gear**
- Held gear stays in the fist in every clip.
- Check long items (bows, quivers, tall hats) against the head in run, hurt and death.

**Shape and color**
- Strong silhouette, 3-4 color groups, contrast between head, torso and legs, one accent.
- Model symmetric parts inside `with b.mirrored():`, then break the symmetry on purpose (a strap, a pouch).
- Faces need real features: brow, nose, cheeks, jaw, eyes. Brims and hoods must not hide the eyes.
- The engine draws both sides of every face. Linings can poke through as dark specks; keep them to a thin hem.
- Trim that must stay straight is geometry, not texture.
- Colors: `material(name, like, dark, light)`, names prefixed per character, mid-value, muted. The shared `iron` shows polka dots on large smooth plates; use a pattern of your own, like `plate()` in `heroknight.py`.

**Budget:** 6000-9000 triangles, one 1024 texture, one material.

## Checking

1. Block out the silhouette, look, refine. Draft often.
2. Full build, then `check_char.py`. Mixamo's edge stretch is p99 2-3 cm, max 8-15 cm. Loose cloth may go over; look at the frame it names.
3. `poses` shows five moments per clip from one side and misses short faults. Also render every run frame from at least yaw 45 and 135, idle from all four, and about 9 frames of each other clip. `picture()` in `build_char.py` does it: pass a list of (pose, yaw).
4. Have someone who didn't build it review it, weighting idle and run first.
5. Report what was looked at and what is still weak. Blender renders are not the game's lighting; it still needs a playtest.

## Hooking it up

- `Scripts/Battler/Units.lua`: an entry in `Units.Rigs` (model, scale and `runRate` as the others, the skeleton's clips) and one in `Units.Classes`.
- Add `Models/Characters/<Name>` to `<Preload>` in every scene that shows it (`Scenes/Battle.xml`, `Scenes/Town.xml`).
- Spawn it: `Run.PARTY` for a hero, `MobN:<Class>` in `Prefabs/Encounters/*.xml` for an enemy.
- Portrait: `Textures/Portraits/`.
