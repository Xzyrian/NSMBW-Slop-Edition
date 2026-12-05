# Piranha Plants: green $A0, green fire-spitting $A4, Venus Fire Trap $A6, and their fireballs (host: SMB3 ObjNorm_Piranha, SObj_Fireball; NSMBW reference: daEnPakkun_c, daEnFirePakkun_c)
Collision: own (every row by hand) - see `_shared_smb3_objects.md` for every row not listed here.
Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: OAT_BOUNDBOX02 ($A6: BOUNDBOX10); OA3_NOTSTOMPABLE; KILLACT_POOFDEATH; not fire
immune. One record for the three: they share `norm_piranha` and differ only in height, the spit
($A4 / $A6) and the box.

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3: not stompable - a stomp hurts | `hit_player1`: `obj_piranha` -> hurt | done | - |
| E02 / E03 / E16 / E22 | NSMBW reference: a Piranha can't be stomped, spun or pounded either | the box test: a hurt (as SMB3) | done | - |
| E10 | SMB3: one fireball kills it (poof) | passes through | missing (shared) | - |
| E12 | SMB3: star - killed (poof) | shared | done | - |
| E14 | SMB3: sliding into it - the hurt test first: it hurts | shared | done | - |
| E18 | SMB3: a kicked shell kills it | `shell_hits` | done | - |
| E35 | SMB3: in its pipe - not bumped | `obj_block_bumped` skips it | done | - |
| E39 | SMB3: KILLACT_POOFDEATH | OS_KILLED -> OS_POOF | done | - |
| hide | SMB3: Piranha_HideInPipe - stays in while a Player stands within $1B | `norm_piranha` case 0, the nearest of 8 players | done | - |
| tail | SMB3: the tail kills it | `obj_tail` | done | - |

## Their fireballs (SObj_Fireball)

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| aim | SMB3: Piranha_SpitFire - near / far speeds towards the Player, World 1 at Timer $28 | towards the nearest of 8 players | done | - |
| E55 | SMB3: SObj_PlayerCollide every other frame - hurts; NSMBW decides the damage | `fires_frame` -> `pl_hurt` | done | - |
| E56 | SMB3: not a star player, not behind the white blocks; rule 4: not in a pipe or a bubble | star and `pp[].on` checked; behind a white block and in a pipe aren't | missing (part) | - |
| E37 | SMB3: cleared at the goal card | `memset(fire)` in `goal_take` | done | - |
| R01-R05 | the projectile rows are for the players' projectiles | - | n.a. | - |
