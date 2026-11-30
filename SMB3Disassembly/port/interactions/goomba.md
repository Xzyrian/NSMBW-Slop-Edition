# Goomba $72 (host: SMB3 OBJ_GOOMBA, ObjNorm_GroundTroop; NSMBW reference: daEnKuribo_c)
Collision: own (every row by hand) - see `_shared_smb3_objects.md` for every row not listed here.
Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: OAT_BOUNDBOX01 | OAT_BOUNCEOFFOTHERS; OA2_GNDPLAYERMOD; OA3_SQUASH; not fire
immune (every SMB3 fireball kills it).

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3: stomped - Object_SetShellState then OS_SQUASHED ($10 frames flat), squish sound, Kill_Tally score | the same (`hit_player1` -> OS_SHELLED -> `objs_frame` OS_SQUASHED) | done | - |
| E10 | SMB3: one fireball kills it (200 points) | passes through | missing (shared) | fireball test, CHANGELOG 147 |
| E12 | SMB3: star - killed, flipped | done (shared) | done | - |
| E14 | SMB3: sliding - a stomp from above becomes a kill; from the side it hurts | shared | done | - |
| E18 | SMB3: a shell kills it | shared | done | - |
| E35 | SMB3: the block under it bumped - killed, 100 points | `obj_block_bumped` (OA3_SQUASH: killed) | done | - |
| E55 | SMB3: touching it from the side hurts (OA2_GNDPLAYERMOD: a player on the ground is hurt even a little above it) | shared, `obj_gndmod` | done | 1-1 death (CHANGELOG 145, 146 tests) |
| E65 | SMB3: walks off ledges, turns at walls, climbs slopes | `norm_groundtroop`; slopes: issue #33 | done | 1-2 (CHANGELOG 146) |
| tail | SMB3: the Raccoon's tail kills it (Enemy_Kill, 100 points) | `obj_tail` | done | - |
| pipe | SMB3: out of a Goomba pipe (CFire_GoombaPipe, `smb3_stage_cannon.inc`): PAL3, Var1 $28 - walks out, X only (no gravity, no walls, touching still hurts), then as any Goomba; made only with the Player on the pipe's output side | `cf_goombapipe`, `norm_groundtroop` Var1 | done | 1-2's first pipe (CHANGELOG 184) |
