# Hammer Bro $81, Boomerang Bro $82, Heavy Bro $86, Fire Bro $87, their hammers and boomerangs (host: SMB3 ObjNorm_HammerBro / ObjNorm_BoomerangBro, SObj_Hammer / SObj_Boomerang; NSMBW reference: daEnHammerBros_c)
Collision: own (every row by hand) - see `_shared_smb3_objects.md` for every row not listed here.
Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: OAT_BOUNDBOX02 (Heavy: BOUNDBOX13); OA2_NOSHELLORSQUASH; OCSPECIAL_HIGHSCORE
(1000 points); KILLACT_JUSTDRAW16X32. Not fire immune. In a map battle (`smb3_stage_battle.inc`)
and in levels (World 1's 1-3 has a Boomerang Bro).

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3: stomped - killed and falling, the kick sound (not the squish), 1000 points | `hit_player1` `obj_bro` branch | done | - |
| E10 | SMB3: one fireball kills it | passes through | missing (shared) | - |
| E12 | SMB3: star kills it | shared | done | - |
| E18 | SMB3: a kicked shell kills it | `shell_hits` | done | - |
| E35 | SMB3: the block under it bumped - killed | `obj_block_bumped` | done | - |
| tail | SMB3: the tail kills it | `obj_tail` -> `enemy_kill` | done | - |
| kinds | SMB3: the Heavy Bro throws heavy hammers; the Fire Bro throws bouncing fireballs | both fight as Hammer Brothers | missing (Worlds 2+) | - |

## Hammers and boomerangs (special objects)

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E55 | SMB3: SObj_PlayerCollide every other frame - hurts | `hams_frame` -> `pl_hurt` | done | - |
| E56 | SMB3: not a star player, not behind the white blocks; rule 4: not in a pipe or a bubble | star and `pp[].on` checked; white block and pipe aren't | missing (part) | - |
| catch | SMB3: the boomerang caught by its thrower on the way back | `hams_frame` | done | - |
| E37 | SMB3: cleared at the goal card | they stay | missing | - |
| battle | SMB3: LevelEvent_TreasureBox - once no brother and no hammer is left, the box | `bt_frame` | done | SMB3_BATTLE_TEST_WIN |
