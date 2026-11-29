# Character packs: characters that exist only while their files are there

Goal (user, 2026-11-28): "the game accepts a set of files which implement custom characters;
without that set of files the character does not exist."

## A pack

One folder per character, `game/mod/characters/<id>/` (the folder's name is the character's id):

| File | What it is |
|---|---|
| `character.ini` | **Required** - its presence makes the character. Keys below. |
| `<body>.brres` | The model, one per body it can be drawn on: `mario.brres`, `luigi.brres` (that character's own `g3d/model.brres` with the new model in it - built by `models/tools/build_char_pack.py`). |
| `portrait.png` | Optional: its picture in the character select and the singleplayer grid (else `ui/characters/<id>/portrait.png`, else nothing). |

```
name    = Spunch      ; shown in the character select (default: the id)
body    = mario       ; mario luigi blue_toad yellow_toad toadette purple_toadette orange_toad black_toad
family  = mario       ; optional: a variant on that character's grid tile
variant = Spunch      ; optional: its name on the variant row
```

Delete the folder (or just its `character.ini`) and the character is gone from the roster, the
select and the grid; nothing else changes.

## What the runtime does

- **Roster** (`runtime/rt_charpack.c`): the built-in characters (`rt_chars.c`, `chars_builtin`),
  then one per pack folder with a `character.ini`, in folder-name order, read once at the first
  use. `ROSTER` / `CHAR_COUNT` in `rt_chars.c` are now that list. Up to `CHARS_MAX` (32) in all.
- **Body**: a pack character borrows a body like Goomba and the retro characters (`body = -1`,
  `prefer` = the ini's body): the preferred one if no other player has it, else the first free.
  Physics, voice, HUD icon, lives and animations are that body's.
- **Model** (`runtime/rt_charmdl.c`, `pack_model`): in `dPlayerMdl_c::loadResources`, a model whose
  player (`dPyMdlBase_c +0x150`, the player number `create()` stores before building) picked a pack
  character gets `mod/characters/<id>/<body>.brres` for the body it's on (by model type: mario,
  luigi, ...). Loaded once into guest memory like the other mod models. On a body it has no file
  for, it looks like that body (logged once).
- Log lines: `[chars] pack spunch: "Spunch" on mario's body (character 13)`, `[chars] model file
  spunch/mario.brres: ... KB at ...`, `[chars] model ... (player 1): Spunch's`.

Limits:
- **Online and save states** keep characters by roster index: every PC in an online game needs the
  same packs (a missing pack shifts the ones after it).
- The Frog suit (SMB3 stage) shows Mario's Frog model for a pack character on Mario's body.
- World-map figure, voice, HUD icon: the body's.

## Making a model file: `models/tools/build_char_pack.py`

```
python models/tools/build_char_pack.py spunchcharmod game/mod/characters/spunch --name Spunch ^
    --body extracted/files/Object/Mario.arc --body extracted/files/Object/Luigi.arc
```

Input: a folder with one unrigged `.obj` (+ `.mtl`, textures) and `rig.json` (landmarks, below).
For each `--body`, `<out>/<body>.brres` is that character's model file with:

- **Every body model** (Super, small, Propeller, Penguin) made the new model, skinned rigidly to
  that model's own skeleton (one bone per vertex, as Nintendo's bodies), scaled so the hips land
  on the body's `skl_root` (Super Mario 28.8 tall, small 15.7, Luigi 33.3).
- **Every head model emptied** (one degenerate triangle): the new model is all body.
- **Textures**: the `.obj`'s textures in one atlas (`player_body.0/.1/.2`, `player_plbody`,
  `player_pbody`; Fire and Ice lightly tinted). Its materials, shaders and animations stay the
  character's own.
- `character.ini` and a placeholder `portrait.png` (a name plate) the first time; kept after.

**Why limbs move, not bones.** Every NSMBW player animation keys every bone's translation (all
262 in `P_rcha`), so bones moved to fit a model would be put back by the first animation. So the
model is fitted to the body's skeleton instead:
- each arm is turned about its shoulder into the T-pose the animations assume, and moved so its
  wrist sits on the body's wrist (hands hold items where the game expects);
- each leg is moved sideways so its ankle is over the body's ankle;
- the torso above `spine_y` follows `spin`, below it `skl_root`.

**rig.json** - landmarks in the `.obj`'s units (+y up, facing +z, its left = +x; right mirrored):
`root` (hips' centre), `spine_y`, `hip`, `knee`, `ankle`, `shoulder`, `elbow`, `wrist`, optional
`arm_min_x` (arm vertices nearer the middle stay on the torso). Each connected piece of the mesh
goes to the chain (torso / leg / arm) most of its vertices are nearest to; within a chain each
vertex takes its segment's bone.

## The first pack: Spunch (`spunchcharmod/`, 2026-11-28)

`sponge_001.obj` (1447 vertices, 2164 triangles; materials `CH_sponge_001`, `FACE_sponge_001`),
rigged with `spunchcharmod/rig.json`: legs 217 vertices each, arms 168 each (turned 42 degrees
into T-pose), torso 677. Verified by reading the files back (`brres_read.py`): all eight body
models parse, and their skinned positions span x +-15.8, y 0-28.8 on Mario (Mario's own body:
+-17.2, 0-22 without the head).

The model's own files are not in the repo (`game/` is ignored; `spunchcharmod/` untracked).

Open:
- `FACE2`-`FACE8` (expressions) aren't used: the face is `FACE1`, baked into the body. A pack
  could later name expression textures for the eye pattern animation (`PH_*`), with the face moved
  into the head model.
- The box follows the spine, not the head (`face_1`): head turns in animations don't turn it.
- Not run in the game yet: built and compiled only (the device's Linux objects were stale).
