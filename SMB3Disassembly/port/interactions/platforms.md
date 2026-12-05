# Log / wooden platforms $26 $27 $28 $36 $37 $38 $3C $44 (host: SMB3 prg002 platforms; NSMBW reference: lifts with a RideableActorCollider, e.g. daLiftRemoconSeesaw_c / the wooden lifts)
Collision: **NSMBW's** for the players: one RideableActorCollider line per platform, owned by
a DUMMY_ACTOR (`smb3_stage_platforms.inc`). SMB3's logic decides how the platform moves.
Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: OAT_BOUNDBOX08 | OAT_WEAPONIMMUNITY | OAT_HITNOTKILL. Inert to shells, the tail,
bumps and fireballs (`obj_inert`).

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| T01 | stand and land on it in every standing state | NSMBW's ride line: every NSMBW state that rides a line | done | CHANGELOG 126 (1-4, 1-6) |
| T02 | riding while carrying, carried, stacked | NSMBW's line handles each rider | not checked | - |
| T03 | SMB3: solid from the top only - jump up through it; no sides | a top line only | done | - |
| T04 | SMB3: walkers, items and shells don't ride platforms | the same (tile detection only) | done (host rule) | - |
| T05 | ground pounding it, a quake on it | NSMBW's line; a pound counts as stood on | not checked | - |
| T06 | jumping off it with its speed; it leaving the screen with a player on it | NSMBW's line gives the speed; deleted off screen (`objs_spawn_delete` with PLAT_W) | not checked (deleted under a rider?) | - |
| stood | SMB3: $36 drops once stood on, $44 starts along its path once stood on | "stood on" = the line's riders, any of 8 players | done | CHANGELOG 126 |
| E10 / E18 / tail / E35 | SMB3: OAT_HITNOTKILL, weapon immune | `obj_inert` | done | - |
| G02 | stops with the world | moves with the objects (shared G02) | missing (shared) | - |
