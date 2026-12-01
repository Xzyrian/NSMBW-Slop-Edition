# More than 8 players (online) - audit and plan

Goal (user, 2026-11-30): raise the player cap above 8 for online play (and dummies); local play
stays at 8 (4 Wii Remotes + 4 GameCube controllers / keyboard).

Target: `MAX_PLAYERS = 32` (user, 2026-11-30), one constant (tools/link_mod.py, out/mod_grow.h).
Local controllers fill slots 1-8 as now; slots 9-32 are online players or dummies only.

## Why the cap is the game's, not the network's

Online play here is lockstep: every PC runs the same game and only buttons are sent
(rt_net.c). An online player is a player slot of that game - the same 8 slots a local
controller uses. So more online players means the game itself running more than 8 players.

## Where the 8 lives (audit, 2026-11-30)

The 8-player support comes from mkwcat's nsmbw-project (v0.6.5, pinned: THIRD_PARTY_NOTICES.md),
which took NSMBW from 4 to 8. Its source defines `PLAYER_COUNT 8` and `CHARACTER_COUNT 8`
once (`d_mj2d_game.h`, "Same as CHARACTER_COUNT") and uses them 516 times in 119 files.

**Rebuilding the module with a bigger PLAYER_COUNT is not an option.** It moves every
function and field, and the port depends on the v0.6.5 binary layout:
534 replaced module functions (`hle_funcs.txt`), about 4,800 module addresses in 42 runtime
files, and 85 decompiled classes (`gm_*.c`) built on its offsets. So the cap is raised inside
the port, structure by structure.

What has to grow, by kind:

1. **The game's global per-player tables** (static, in the module's data). Examples:
   - `daPyMng_c`: m_playerID, m_yoshiID, mCourseInList, m_yoshiFruit, mPlayerEntry,
     mPlayerType, m_quakeTimer, m_star_time, mRest...
   - `dStartInfo` / dInfo: mPlayerIndex, mPlayerMode, mIsEntry, mCoin, mRest, mCreateItem.
   - `dRemoconMng_c::mpConnect`, the game key (one per controller channel), `daPyDemoMng_c`'s
     mExPlayerIDs.

   These can move: `tools/link_mod.py` links the module itself and sees all 14,448
   relocations, so a table can be given new, larger space at link time, with every reference
   following. Native code that names these addresses (e.g. gm_info.c `DAPYMNG_PLAYER_TYPE`
   0x8185E93C, gm_d_player.c `PY_TYPE_MOD`) is updated with them.

2. **Loop bounds and checks** (`for (i = 0; i < 8; i++)`, `if (n >= 8)`) in module code,
   compiled in as constants. These are found and changed per function: in the recompiled
   module through the patch tables (`mod_patches.py`), in decompiled classes in their C.

3. **Per-player arrays inside objects** (fixed offsets in a class). Examples:
   - layouts: the character select's 8 cards (`dNumberOfPeopleChange_c`), the HUD
     (`dGameDisplay_c`), `dStockItem_c`, `dCourseSelectManager_c`, `dMultiCourseSelect_c`;
   - actors: goal pole, red coins / red ring, water stream, wire, nice boat, ship gear,
     reverse block, next-goto block, tarzan ivy, remocon balance lift, `dPc_c`;
   - bosses' demos: Koopa Jr., castle Kokoopa 1st / 2nd, `d_a_floor_jr_c`;
   - the stage scene (`d_s_stage.h`), the world-map SE manager.

   About 30 classes. These can't grow in place, because the fields after the array would move.
   Each class's functions that touch the array are decompiled (track B, docs/DECOMP.md) with
   the array moved to a tail of N entries, or, for minor actors first, guarded so players 9+
   are skipped instead of writing past the array.

4. **Character-indexed data.** The game also keys players by *character*: the start info
   keeps lives, coins, power-up and "entered" per character type, and the player manager maps
   character to player. With 8 characters, 8 players is also the most the game can tell
   apart. So players 9-32 need character identities 8-31 of their own: duplicates of the 8
   bodies (Mario 2, Luigi 2, ...) drawn with a hue shift (our renderer, per player). This is
   the "hue-shifted duplicates" idea, and it is required, not just cosmetic.

5. **2D layouts drawn for 8**: the HUD's lives row, the character select's cards, the world
   map's player icons. Online with 9+: a compact list for the extra players.

6. **The port's own code**: rt_remotes (8 slots), rt_net (`MAXPEER`, `[8]` rings, `slots[4]`,
   protocol fields), rt_chars (8 bodies), rt_gamesetup, rt_dummies (7 dummies), the decompiled
   classes with `< 8` loops.

## Progress

- **Stage 1 done (CHANGELOG 193):** the daPyMng_c tables are 32 long (link time), players 9-32
  are created, run and are drawn (RT_TEST_EXTRA_PLAYERS=n). Up to 8 players: unchanged.
- **Stage 2 done (CHANGELOG 194):** identities 9-32 for players 9-32 (8 skipped: it's the game's
  "nobody"), body t & 7, hue-shifted copies of the body's model file (rt_huedup.c). Tables are 33
  long. The actor's own type is the body; players 17-32 are constructed through a slot swap.

## Plan (stages; each is its own commits and CHANGELOG entries)

1. **Feasibility spike**: move the `daPyMng_c` / start-info tables to 32-entry space at link
   time, raise the player-manager's loops, and get a 9th player actor into a level (test hook,
   no menus). This is the riskiest step and shows whether the rest is practical.
2. **Identities**: characters 9-32 as hue-shifted duplicates (done: identity in the tables, body in the actor, copied model files).
3. **Level play for 9-32**: the remaining global tables, the game key / controller channels for
   slots 9-32, camera and scroll with 32, the HUD, then the actor classes in kind 3 by how
   often they appear (goal pole first).
4. **Online and dummies**: rt_net to 32 slots (protocol version bump), rt_remotes (slots 9-32:
   online / dummy only; local stays at 8), dummies up to 31.
5. **Menus**: the online character select and lobby with more than 8 players, the world map.

Unknowns: places that assume 8 without naming it (found by testing with 9+ players). Each
stage is tested headless with dummies before it's pushed.
