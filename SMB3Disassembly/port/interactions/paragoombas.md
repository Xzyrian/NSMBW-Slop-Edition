# Para-Goomba $73, the Micro-Goomba dropper $74 and its Micro-Goombas (host: SMB3 ObjNorm_ParaGoomba / ObjNorm_ParaGoombaBomber / SObj_Microgoomba; NSMBW reference: daEnPataKuribo_c (Para-Goomba), Mini Goombas `daEnMameKuribo_c` with STATUS_FOLLOW_MAME_KURIBO)
Collision: own (every row by hand) - see `_shared_smb3_objects.md` for every row not listed here.
Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: OAT_BOUNDBOX01 (no OAT_BOUNCEOFFOTHERS); OA3_SQUASH; OCSPECIAL_KILLCHANGETO the
Goomba. Not fire immune. The Micro-Goombas are special objects (SObj), not objects.

## Para-Goomba $73 and the dropper $74

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3: stomped - its wings come off (KILLCHANGETO: only the ID; palette kept), 100 points; it walks on as a Goomba | `hit_player1` | done | - |
| E10 | SMB3: one fireball kills it | passes through | missing (shared) | - |
| E35 | SMB3: the block under it bumped - killed (OA3_SQUASH) | `obj_block_bumped` | done | - |
| E69 | SMB3: no OAT_BOUNCEOFFOTHERS - it doesn't turn from others | `obj_bounce_others` false | done | - |
| tail | SMB3: the tail kills it | `obj_tail` | done | - |

## Micro-Goombas (SObj_Microgoomba)

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| stick | SMB3: SObj_PlayerCollide - it sticks to the Player (Data 5), rides it, holds it to a walk (Player_UphillSpeedVals $16); a new button press shakes it (-1), every 16 ticks it holds on (+1) | `mgs_frame`: the same for each of 8 players (the first touched); NSMBW's speed capped at 1.375 | done | - |
| E12 | SMB3: a star player - it flops off and isn't caught | `pp[].star`: off, not caught | done | - |
| E10 / tail / E18 | SMB3: special objects aren't hit by fireballs, the tail or shells | none | done (host rule) | - |
| E37 | SMB3: the goal card clears every special object | they stay | missing | - |
| E56 | SMB3: not while the Player is behind the white blocks | `wb_hidden` | done; pipe and bubble: `pp[].on` | - |
| E07 / E60 | NSMBW reference: Mini Goombas stick to any player (STATUS_FOLLOW_MAME_KURIBO) | each Micro-Goomba sticks to the first player it touches | done | - |
| G02 | stops with the world | runs with the objects (shared G02) | missing (shared) | - |
