# End-level card $41 (host: SMB3 ObjNorm_EndLevelCard / ObjHit_EndLevelCard, prg002; NSMBW reference: the goal pole, daEnGoalPole_c, and dEn_c's StateID_DieGoal)
Collision: own (every row by hand). Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: OAT_BOUNDBOX01 | OAT_FIREIMMUNITY | OAT_HITNOTKILL. Inert to every attack
(`obj_inert`, issue #28).

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| take | SMB3: any touch by the Player takes it (ObjHit_EndLevelCard); the roulette mushroom / flower / star every 8 frames | `goal_card`: the first of 8 players whose box meets it | done | SMB3_STAGE_TEST_CARD |
| E10 / E12 / E18 / tail / E35 | SMB3: OAT_HITNOTKILL, fire immune - nothing harms it | `obj_inert` | done | - (issue #28, CHANGELOG 145) |
| E37 | SMB3: on-screen objects poof **with a coin popping out of each** (coin sound); off-screen ones deleted; **all special objects cleared**; Player_StarInv 0; Level_PSwitchCnt 0 | the poof and the deletes; Piranha fireballs cleared. No coins or coin sound; hammers, boomerangs and Micro-Goombas stay; a star and a P-switch keep running | missing (part) | - |
| L05 | rule 1: the goal sequence is the character's. NSMBW characters: controls lock, NSMBW's goal pose. NES characters (CHARACTERS_AND_GAMES.md): SMB3's walk right off screen | `goal_players`: every player in play under NSMBW's control demo, NSMBW characters pose; NES characters only stop | missing (NES walk: issue #32) | - |
| L05 | players in bubbles, dead or out of play at the card | not in `pp[].on`: they can't take it and aren't put in the demo | not checked (what happens to them through the clear) | - |
| cards | SMB3: the card into Inventory_Cards; three - 1 / 2 / 3 / 5 lives (EndLevelCard_xUpByMatch), to player 1 | `goal_take`, the x-ups to `sb_first_player()` | done | - |
| time | SMB3: DoTimeBonus after the course clear music, 50 a second | `do_time_bonus` | done | - |
| G01 | SMB3: kept once taken, wherever the camera goes (issue #16) | `objs_spawn_delete` skips a taken card | done | issue #16 |
