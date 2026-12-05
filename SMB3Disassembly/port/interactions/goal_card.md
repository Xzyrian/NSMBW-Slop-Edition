# End-level card $41 (host: SMB3 ObjNorm_EndLevelCard / ObjHit_EndLevelCard, prg002; NSMBW reference: the goal pole, daEnGoalPole_c, and dEn_c's StateID_DieGoal)
Collision: own (every row by hand). Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: OAT_BOUNDBOX01 | OAT_FIREIMMUNITY | OAT_HITNOTKILL. Inert to every attack
(`obj_inert`, issue #28).

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| take | SMB3: any touch by the Player takes it (ObjHit_EndLevelCard); the roulette mushroom / flower / star every 8 frames | `goal_card`: the first of 8 players whose box meets it | done | SMB3_STAGE_TEST_CARD |
| E10 / E12 / E18 / tail / E35 | SMB3: OAT_HITNOTKILL, fire immune - nothing harms it | `obj_inert` | done | - (issue #28, CHANGELOG 145) |
| E37 | SMB3: on-screen objects poof **with a coin popping out of each** (coin sound); off-screen ones deleted; **all special objects cleared**; Player_StarInv 0; Level_PSwitchCnt 0 | `goal_take` (#57): each object on screen poofs and a coin pops out (SOBJ_POPPEDOUTCOIN: -$28, gravity 2; at $20 a coin earned and 1000 points), the coin sound once; Piranha fireballs, hammers, boomerangs, Micro-Goombas cleared; NSMBW's endStar for each player (its own goal pole does the same); the P-switch stops and its tiles go back; Kill_Tally 0; a carried shell let go | done (#57). Tested: 1-1, the card taken with a Goomba on screen - the poof, the coin, 1000, coins 1. Not run: a star, a P-switch, hammers at the card | 2026-11-28 |
| L05 | rule 1: the goal sequence is the character's. NSMBW characters: controls lock, NSMBW's goal pose. NES characters (CHARACTERS_AND_GAMES.md): SMB3's walk right off screen | `goal_players`: every player in play under NSMBW's control demo, NSMBW characters pose; NES characters only stop | missing (NES walk: issue #32) | - |
| L05 | players in bubbles, dead or out of play at the card | not in `pp[].on`: they can't take it and aren't put in the demo | not checked (what happens to them through the clear) | - |
| cards | SMB3: the card into Inventory_Cards; three - 1 / 2 / 3 / 5 lives (EndLevelCard_xUpByMatch), to player 1 | `goal_take`, the x-ups to `sb_first_player()` | done | - |
| time | SMB3: DoTimeBonus after the course clear music, 50 a second | `do_time_bonus` | done | - |
| G01 | SMB3: kept once taken, wherever the camera goes (issue #16) | `objs_spawn_delete` skips a taken card | done | issue #16 |
