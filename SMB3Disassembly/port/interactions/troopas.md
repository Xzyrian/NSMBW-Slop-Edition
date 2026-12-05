# Koopa Troopas: green $6C, red $6D, hopping green Paratroopa $6E (host: SMB3 ObjNorm_GroundTroop / ObjNorm_RedTroopa; NSMBW reference: daEnNoko_c, daEnShell_c)
Collision: own (every row by hand) - see `_shared_smb3_objects.md` for every row not listed here.
Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: OAT_BOUNDBOX01 | OAT_BOUNCEOFFOTHERS; OA3_DIESHELLED; OA2_GNDPLAYERMOD (green and
red, not the Paratroopa); the Paratroopa has OCSPECIAL_KILLCHANGETO the green Troopa. None is fire
immune.

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3: stomped - into its shell (Object_SetShellState, Timer3 $FF), the Paratroopa loses its wings (green Troopa); a shell stomped is kicked for points | `hit_player1`: `set_shell`, KILLCHANGETO, PRG000_D2A2 kick | done | - |
| E10 | SMB3: one fireball kills it, shell and all (flipped, falling) | passes through | missing (shared) | - |
| E12 | SMB3: star - Enemy_Kill; DIESHELLED: shelled upside down, then scored and killed | shared | done | - |
| E18 | SMB3: its kicked shell kills what it meets, score climbing with its kills; two shells kill each other | `shell_hits` | done | - |
| E27 | SMB3 / NSMBW split: run held - picked up with NSMBW's carry pose; else kicked; SMB1 Mario never carries (issue #29) | `hit_player1`, `carry_begin` | done | - |
| E35 | SMB3: the block under it bumped - knocked into its shell, upside down | `obj_block_bumped`: `set_shell` | done | - |
| E47 | SMB3: a held shell wakes after Timer3 and walks off, or dies if it wakes against a wall; NSMBW drops it when the holder is hit | `shell_wake`, `smb3_stage_carry_release` | done | - |
| E48 | SMB3: a kicked shell bumps blocks in its way (a brick breaks), turns at walls, hurts players who don't chase it | `objs_frame` OS_KICKED, `hit_block` with `bump_self` | done | - |
| E65 | SMB3: the red one turns at ledges; the green walks off; the Paratroopa hops | `norm_redtroopa`, `norm_groundtroop` | done | - |
| tail | SMB3: the tail knocks it into its shell upside down (Enemy_Kill, DIESHELLED) | `obj_tail` -> `enemy_kill` | done | - |
| shell + slope | SMB3: a kicked shell follows slopes; a player sliding into a shell kicks it, then kills it (PRG000_D1DB) | slopes: shared `world_detect`; slide: shared | done | - |
