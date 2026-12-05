# Shared: every SMB3 object in the stage (host: SMB3; NSMBW reference: `dEn_c`, `daEnKuribo_c`)

Collision: **own, every row by hand**. `smb3_stage_enemies.inc` runs SMB3's object engine (slots
0-4, `ob[]`) with SMB3's box test (`obj_box` / `pl_box` / `intersect`). None of the objects is a
`dEn_c` and none has a `dCc_c` collider. Anything NSMBW sends as an attack type (fireball, ground
pound, spin...) never reaches them. The only player facts they see are the flags in `pp[]`:
small, on the ground, running, star, `isNoDamage`, can carry, sliding.

The per-object records list only the rows where an object differs from this one.

Audited 2026-11-28 against the code at 8cefb23, by reading. A "Tested in" entry names the test
that showed it; "-" means read from the code only.

Status: **done**: does what the reference says. **missing**: the reference has an answer and we
don't. **open (section 2)**: waits on the user's decision for NSMBW-only actions. **n.a.**: can't
happen in an SMB3 stage (the reason given). **not checked**: needs a test or more reading.

## 4.1 Receiving: stomps

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E01 | SMB3 (host, rule 4): Player_HitEnemy's stomp window (top above the object's Y-19, falling or a kill already), then squash / shell / wings off / kill by attributes, score by Kill_Tally. NSMBW (character): its own bounce | `hit_player1`: the window, OA2_GNDPLAYERMOD, OA3_SQUASH / DIESHELLED / KILLCHANGETO / NOTSTOMPABLE; bounce by NSMBW's `PlayerFumiJump` (vtable +0x3FC); SMB3's squish sound | done | - |
| E02 | NSMBW: Mini's stomp (Enfumi_check 2): the walkers' base (fn_80031790) does nothing - the enemy walks on; Mini bounces 0.8125 of the jump (`MameFumiJumpSet`) | rule (a), `nsmbw_action`: from above the enemy is left alone, Mini bounces 3.25; a shell is kicked as before. Mini's own box (6 x 7 at the feet, `pl_box`) | done (#55). Tested: Mini stomps 1-1's Goomba, it walks on | 2026-11-28 |
| E03 | NSMBW: spin-jump stomp (Enfumi_check 3): killed - setDeathInfo_SpinFumi, DieFall (walkers' fn_80031870, the Goomba's fn_3_B4770, daEnShell_c's); the normal stomp jump | rule (a): from above, killed upside down (SMB3's kick sound, Kill_Tally score) and NSMBW's stomp jump; a shell stomped as before | done (#55). Tested: a spin jump onto a Goomba kills it | 2026-11-28 |
| E04 | NSMBW: Yoshi's stomp | - | n.a.: there is no Yoshi in an SMB3 stage | - |
| E05 | SMB3: Kill_Tally per player, back to 0 on the ground; 100 ... 8000, then 1-ups | `kill_tally[8]`, `obj_score` (tally + 5, capped at the 1-up); reset on the ground in `objs_frame` | done | - |
| E06 | NSMBW: no hit above the top of the screen (`CeilCheck`). SMB3: no such rule | none, as SMB3 | done (host rule) | - |
| E07 | NSMBW: a separate no-hit timer per player, so two players stomping on the same frame both bounce. SMB3: one Player, Timer2 | after a stomp, the object's single Timer2 (8) blocks every player. A second player on the same frame passes through it: no bounce, no hurt | missing | - |

## 4.1 Receiving: attack types

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E10 | SMB3 (host): PlayerProj_HitObject (prg007): the fireball poofs, the kick sound, HitCount down or killed (Y -$34, X +-$0C by the fireball's way), 100 points; OAT_FIREIMMUNITY objects ignore it. NSMBW: `hitCallback_Fire` | `objs_fireballs`: each NSMBW PL_FIREBALL against `ob[]` by Projectile_BBox; the fireball deleted; SMB3's outcome (issue #56) | done | 1-1 fireball test, CHANGELOG 150 |
| E11 | NSMBW: ice ball freezes (hitCallback_Ice, StateID_Ice; dIceMng_c 480 frames) | rule (a): `objs_iceballs` (the ball's 12 x 12 box against the body), OS_FROZEN: an ice block drawn about SMB3's still sprite, stood on (a rideable line), carried and thrown (it slides; a wall or an enemy breaks it, that enemy dies), broken by a ground pound / drill from above, melted by a fireball, thawing after 480 frames (shaking the last 64) | done (#55). Tested: freeze, carry, throw (broke on a wall), stand on top, pound breaks it, thaw. Not run: a frozen Piranha / brother, the fireball melt | 2026-11-28 |
| E12 | SMB3: Player_StarInv - Enemy_Kill, the kick sound, Kill_Tally score | `hit_player`: `enemy_kill`; DIESHELLED objects scored and killed too | done | - |
| E13 | NSMBW: ice breaking | - | n.a.: nothing freezes (E11) | - |
| E14 | SMB3: Player_Slide (PRG000_D1DB): the usual test, then an object out of Normal killed (kick sound, no points) | `hit_player`, issue #40: NSMBW's Slip state counts as sliding | done | - (CHANGELOG 146; not run) |
| E15 | NSMBW: Bowser's fire | - | n.a. | - |
| E16 | NSMBW: ground pound - DieFall, the stomp combo score, no bounce (the pound goes on); daEnShell_c's the same; a Piranha refuses it | rule (a): while HIP_ATTACK_FALL (not Mini) any touch kills (upside down, the kick sound, Kill_Tally), no bounce; Piranhas hurt as before | done (#55). Tested: 1-1, a ground pound kills a Goomba | 2026-11-28 |
| E17 | NSMBW: fence punch | - | n.a.: SMB3 levels have no fences | - |
| E18 | SMB3: a kicked or held shell kills what it meets (ObjectToObject_HitTest). NSMBW: thrown objects and players | `shell_hits`: SMB3's, both ways, score by the shell's kills. A thrown player: NSMBW gives him no attack (a jumping player's body), so the box test is NSMBW's outcome too (#55) | done (SMB3 shells); thrown players done (#55, no code) | - |
| E19 | NSMBW: Penguin belly slide (hitCallback_PenguinSlide): DieFall, the Piranha too (setDeathInfo_Other); recoil only for actor property 0x200, which no SMB3 object has | rule (a): PENGUIN_SLIDE kills on any touch (no longer SMB3's slide rule) | done (#55). Tested: a Penguin slide kills a Goomba | 2026-11-28 |
| E20 | NSMBW: the spin attack box | - | n.a.: not dispatched to enemies | - |
| E21 | unknown | - | n.a. | - |
| E22 | NSMBW: propeller drill (hitCallback_Spin): DieFall, no bounce; a Piranha refuses it | rule (a): while SPIN_HIP_ATTACK_FALL any touch kills, no bounce | done (#55). Tested: a drill kills a Goomba | 2026-11-28 |
| E23 | NSMBW: FIRE_2 | - | n.a.: no sender in an SMB3 stage | - |
| E24 | NSMBW: Yoshi's tongue | - | n.a.: no Yoshi | - |
| E25 | YOSHI_MOUTH | - | n.a. | - |
| E26 | NSMBW: pipe cannon | - | n.a.: SMB3 stages have no pipe cannons | - |
| E27 | SMB3 (host) for the object: shells carried while B (run) is held; NSMBW (character): its carry pose, no pick-up while carrying anything | `hit_player1` + `carry_begin`: run held and `cancarry` (nothing carried; SMB1 Mario never, issue #29) | done | - (SMB1 Mario: CHANGELOG 145, not run) |
| E28-E30 | Yoshi's spit, fire, ICE_2 | - | n.a.: no Yoshi | - |
| E31 | sand pillar | - | n.a. | - |
| E32 | uncalled hooks | - | n.a. | - |

## 4.1 Receiving: everything else

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E35 | SMB3: Object_HandleBumpUnderneath - walkers flipped and killed / shelled, the kick sound, 100 points | `obj_block_bumped`: what stands on the bumped block, not the shell that bumped it | done | - |
| E36 | NSMBW: quakes | - | n.a.: nothing quakes in an SMB3 stage | - |
| E37 | SMB3: ObjHit_EndLevelCard - every object on screen poofs **and a coin pops out of it with the coin sound** (SOBJ_POPPEDOUTCOIN); off-screen ones deleted; **every special object cleared** (hammers, boomerangs, Micro-Goombas, Piranha fireballs); Player_StarInv 0, the P-switch off | `goal_take`: the poof and the deletes, the Piranha fireballs cleared. No coins, no coin sound; hammers, boomerangs and Micro-Goombas stay; the star and the P-switch run on | **missing** (part) | - |
| E38 | SMB3: below the level, deleted; lava; quicksand (World 2) kills | deleted at Y $200 or below (`objs_spawn_delete`); no lava or quicksand for objects | done (falling out); missing (lava, quicksand - not in World 1) | - |
| E39 | SMB3: the right death per cause - killed (flipped, falling), squashed, poof (Piranhas: KILLACT_POOFDEATH) | OS_KILLED, OS_SQUASHED, OS_POOF as SMB3 | done | - |
| E39a | NSMBW HitSpin | - | n.a. | - |

## 4.1 Frozen, carried, eaten

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E40-E46 | NSMBW: frozen enemies | - | n.a. until E11 is decided (nothing freezes) | - |
| E47 | SMB3: a held shell follows the hands, wakes up and walks away or dies against a wall; NSMBW drops it when the holder is hit or enters a pipe | `objs_carry_pos` (NSMBW's `calcCarryPos`), `shell_wake`, `smb3_stage_carry_release` | done | - |
| E48 | SMB3: thrown into an enemy, a block, a wall, a player | `shell_hits`; the kicked shell bumps blocks; a kicked shell hurts players unless they chase it | done | - |
| E49-E51 | Yoshi eating | - | n.a. | - |

## 4.1 Dealing damage

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E55 | NSMBW (character): `setDamage` - power-down, death, bubble | `pl_hurt`: NSMBW's `setDamage` (vtable +0x3F4) | done | - |
| E56 | Rule 4: not while invincible, blinking, in a bubble, in a demo, hidden; NSMBW also not while off screen (STATUS_DISPLAY_OUT_NO_DAMAGE) | `hit_player1`: `isNoDamage`, star; `hit_players`: out of play, bubble, behind a white block, in a pipe. Off screen isn't checked. The Piranha fireballs (`fires_frame`) skip the white-block and pipe checks | done (main path); missing (off screen; projectiles' white block / pipe) | - |
| E57 | fences | - | n.a. | - |
| E58 | Yoshi | - | n.a. | - |
| E59 | SMB3: touched from below or the side - hurt | the box test: hurt | done | - |
| E60 | NSMBW: each of the 8 players separately | one Timer2 per object (see E07) | missing | - |

## 4.1 Movement and the world

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| E65 | SMB3: Object_WorldDetect - walls, slopes (slope levels), ledges, ceilings | `world_detect`, slope shapes; the wall probe near the top on slopes (issue #33) | done | 1-2, CHANGELOG 146 |
| E66 | SMB3: walkers don't ride platforms | the same | done (host rule) | - |
| E67 | SMB3: Objects_InWater - slower, splash | none | missing (no water level with walkers in World 1) | - |
| E68 | SMB3: quicksand; ice floors | none | missing (World 2 and later) | - |
| E69 | SMB3: Object_BumpOffOthers (OAT_BOUNCEOFFOTHERS) | `bump_off_others` | done | - |
| E70 | NSMBW bounce / jelly | - | n.a. | - |
| E71 | NSMBW: enemies dance to the music | none (SMB3's don't) | n.a. (host rule) | - |
| E72 | SMB3 for one Player; here the nearest of 8 | `near_pl`, `xdiff` | done | - |

## 5. For every object

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| G01 | spawn and delete by NSMBW's wide view | `objs_spawn_delete` / `objs_first_spawn` use NSMBW's camera (dBgParameter_c +56 / +64) | done | - |
| G02 | stop when the world stops. SMB3: Player_HaltGame during a power-up, a death. NSMBW: `mExecStopReq` | objects run only on frames a player's `executeMain` ran (the pause menu stops them). The player changing power-up, and the dying player, still run, so SMB3's objects keep moving through NSMBW's power-up freeze and a death | missing (by reading) | - |
| G03 | every player, 1 to 8; not bubbles or the dead | `pp[8]`; `on` leaves out flags 4 and 53 | done | - |
| G04 | layers and culling | drawn by the stage's own quads | not checked | - |
| G04a | no collision while carried or dying | states gate `hit_players` (Normal-Kicked) | done | - |
| G05 | the host's sounds (rule 5) | SMB3's `sfx_player` / `sfx_level1` | done | - |
| G06 | the host's score; lives through NSMBW | `SG.score`; `give_life` to NSMBW's rest | done | - |
| G07 | save states and online play | the state is static C memory (`ob[]`, `pp[]`...), which save states keep; no clock reads | not checked | - |
| G08 | restart, the map, game over: reset | `objs_reset` at each level start | done | - |
| G09 | SMB3 mode only; every character | the box comes from NSMBW's position for every character (80% models, Retro Mario) | done | - |
| G10 | a headless scenario per row | `SMB3_STAGE_TEST_OBJ`, `_SHELL`, `_ONLY`, `_NOENEMY`, `SMB3_OBJ_TRACE` exist; most rows have no scenario | missing (most rows) | - |
