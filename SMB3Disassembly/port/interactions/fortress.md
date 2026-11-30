# Podoboo $9E, Rotodisc $5A / $5B, Dry Bones $3F, Boom Boom $4B and his (?) ball $4A (host: SMB3 ObjNorm_Podoboo / ObjNorm_RotoDisc / ObjNorm_DryBones / ObjNorm_BoomBoom / ObjNorm_BoomBoomQBall; NSMBW references: daEnBubble_c (lava bubble), the fire bar, daEnKaron_c (Dry Bones), dEnBoss_c (the Koopalings))
Collision: own (every row by hand) - see `_shared_smb3_objects.md` for every row not listed here.
Written 2026-11-30 (CHANGELOG 179-183), code in `smb3_stage_fortress.inc`; tested headless in World 1's tower (1-Fortress).

SMB3 attributes: Podoboo OA3_NOTSTOMPABLE, OAT_FIREIMMUNITY, OA3_TAILATKIMMUNE. Rotodisc
OA3_NOTSTOMPABLE, OAT_WEAPONIMMUNITY, OAT_HITNOTKILL, OA3_TAILATKIMMUNE. Dry Bones OAT_FIREIMMUNITY,
OA3_TAILATKIMMUNE (ObjHit_DryBones). Boom Boom OAT_BOUNDBOX13, OA2_STOMPDONTCARE, OA3_TAILATKIMMUNE,
KILLACT_NORMALANDKILLED, Objects_IsGiant. The ball OAT_FIREIMMUNITY, OAT_HITNOTKILL, OA3_TAILATKIMMUNE.

## Podoboo and Rotodisc (hazards)

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3: OA3_NOTSTOMPABLE - a stomp hurts | `hit_player1` `obj_notstompable` | done | CHANGELOG 179, 180 |
| E03, E16, E19, E22 | NSMBW: a lava bubble or a fire bar can't be pounded, drilled, spun on or slid into - it hurts | `nsmbw_action` returns 0 for them: the hurt | done | - (CHANGELOG 183) |
| E10 | SMB3: the Podoboo - the fireball poofs; the Rotodisc - it goes through | `obj_fireimmune`, `obj_weaponimmune` | done | - |
| E11 | NSMBW: the lava bubble freezes; SMB3: the Rotodisc is weapon-immune | the Podoboo freezes (not while hidden in the lava); the Rotodisc lets the ball through | done (the Podoboo's frozen block in lava: open) | - |
| E12 | SMB3: a star kills the Podoboo; the Rotodisc (HITNOTKILL) stays | shared star path | done | - |
| E18 | SMB3: a shell kills the Podoboo, not the Rotodisc | `shell_hits` `obj_hitnotkill` | done | - |
| tail | SMB3: OA3_TAILATKIMMUNE | `obj_tail` skips them | done | - |
| E38 | SMB3: the Podoboo hides in the lava, its splash | hidden by its timer; no splash (Podoboo_Splash) | missing (splash) | - |

## Dry Bones

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3 / NSMBW: stomped - it crumbles, gets up again | `drybones_hit` | done | CHANGELOG 181 |
| E02 | NSMBW: Mini's stomp | crumbles it (as a stomp) | open (NSMBW's outcome not checked) | - |
| E03, E16, E22 | NSMBW: spin jump, ground pound, drill from above crumble it | the stomp test: from above it crumbles | done | - |
| E10 | SMB3 / NSMBW: fire-immune | `obj_fireimmune`: the fireball poofs | done | - |
| E11 | NSMBW: an ice ball freezes it | the shared ice | done | - |
| E12 | SMB3: a star kills it | `drybones_hit` | done | - |
| E18 | SMB3: a shell kills it | `shell_hits` | done | - |
| E19 | NSMBW: the Penguin's slide | it hurts (the box test) | open | - |
| E55 | SMB3: touching it standing hurts; in a heap nothing | `drybones_hit` | done | CHANGELOG 181 |

## Boom Boom and the (?) ball

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3: a giant - stomped from 8 above, falling: squashed, the next state; on his spiky shell (frame 7) it hurts; the third stomp kills | `bb_hit` | done | CHANGELOG 182 (one stomp) |
| E07, E60 | per player | each player tested in turn; his Timer2 after a stomp holds off everyone, as SMB3's one Player | done | - |
| E10 | SMB3: HitCount 37 - the fifth fireball kills | the shared fireballs with his box $D; `norm_boomboom` at $20 | done | CHANGELOG 182 |
| E11 | NSMBW: a boss isn't frozen | an ice ball counts as a fireball (not frozen) | done (NSMBW's boss damage from ice: open) | - |
| E12 | SMB3: a star kills him - the ball at $70 of his screen | `bb_hit` -> `boomboom_killed` | done | - |
| E16, E22, E03 | NSMBW: a boss takes a ground pound / drill / spin stomp as a stomp | from above, the stomp test | done | - |
| E18 | SMB3: a shell kills him (no HITNOTKILL) - the ball | `shell_hits` -> `boomboom_killed` | done | - |
| E19 | NSMBW: the Penguin's slide into a boss | it hurts (the box test) | open | - |
| tail | SMB3: OA3_TAILATKIMMUNE | `obj_tail` skips him | done | - |
| E55 | SMB3: touching him (not a stomp) hurts | `bb_hit` -> `pl_hurt` | done | CHANGELOG 182 |
| G02 | stops with the world | the shared halt | done | - |
| scroll | SMB3: the scroll locked in his room once he wakes | not done: the players can walk back out | missing | - |
| ball | SMB3: taken - MUS1_BOSSVICTORY, DoTimeBonus, Map_DoFortressFX, Level_ExitToMap | `norm_qball` | done | CHANGELOG 182 (the lock busted on the map) |
| G03 | SMB3: one Player takes the ball; NSMBW: every player | the first player to touch it | open | - |
