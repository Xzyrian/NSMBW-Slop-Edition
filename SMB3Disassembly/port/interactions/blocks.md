# SMB3's ? blocks, bricks, note blocks, P-switch and white blocks (host: SMB3 Level_DoBumpBlocks / LATP_*; NSMBW reference: daEnBlockMain_c, the ? block and brick, `BLOCKS_NSMBW_VS_SMB3.md`)
Collision: NSMBW's tile collision (the SMB3 tiles given NSMBW unit flags, `smb3_stage.c`); the hits
are SMB3's (`hit_block`), read from NSMBW's head / ground-pound flags. Audited 2026-11-28, code at
8cefb23, by reading. Section 4.2 rows.

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| B01 | SMB3: small bumps a brick, big breaks it; NSMBW: Mini bumps | head flag (`PL_BG_CROSS1` & 2): `big` = not small and not Mini | done | - |
| B02 | a head hit while carrying a player, an object, on Yoshi | the carrier's own head flag; a player carried on top isn't checked | not checked | - |
| B03 | the top of a stack hits; the ones below don't | each player's head flag | not checked | - |
| B04 | a thrown player; one jumping off another's head | head flag only | not checked | - |
| B05 | ground pound from above: small bumps it down, big breaks a brick and falls on; the item comes out below (the leaf: out of the top - rule 6) | `STATUS_HIP_FALL`: `hit_block(..., down)`, `hit_pound` | done | CHANGELOG 128 |
| B06 | propeller drill from above; propeller flight from below | flight: the head flag (done). The drill isn't STATUS_HIP_FALL, so it hits nothing | missing (the drill) | - |
| B07 | spin jump from below; the tail from the side | head flag; `obj_tail`'s block hit (`hit_block` from the tail at frames $0C / $09) | done | - |
| B08 | a kicked shell from the side: bumps; a brick breaks whatever its size | OS_KICKED wall -> `hit_block` with `bump_self` | done | - |
| B09 | a shell or enemy hitting it from below | SMB3 objects don't go up into blocks | n.a. (host) | - |
| B10 | Yoshi | - | n.a.: no Yoshi | - |
| B11 | fireballs and ice balls do nothing | nothing | done | - |
| B12 | two players on one block in the same frame; hit again while it bounces | the block is TILEA_BLOCKBUMP_CLEAR while it bounces: the second hit finds nothing | done | - |
| B13 | not while in a pipe, a door, a bubble, a demo, dying | NSMBW gives no head flag then | done (by NSMBW) | - |
| B20 | an enemy standing on it dies | `obj_block_bumped` | done | - |
| B21 | SMB3: a coin above a brick is collected (LATP_GetCoinAboveBlock) | `hit_block` case 6, to the hitter (`hit_who`) | done | - |
| B22 | SMB3: an item on top hops (Object_HandleBumpUnderneath for power-ups) | only `ob[]` is bumped; the power-up (`items[]`) isn't | missing | - |
| B23 | SMB3: a player standing on it isn't bounced (a ? block); a note block bounces it | note blocks: `note_frame`; others nothing | done | - |
| B24 | a shell on it | `obj_block_bumped` covers shells | done | - |
| B30 | SMB3: the item by the hitter's size (small: a mushroom); its direction | LATP_Q / `hit_block`, `mush_fall` | done | - |
| B31 | **agreed exception (rule 6): one power-up per player in the game** | NITEM 1: one item, SMB3's slot 5 | **missing** | - |
| B32 | SMB3: coins, the 10-coin brick (200 frames, 10 coins), to the hitter | `pop_coin`, `b10` | done | - |
| B33 | SMB3: 1-up, star, vine, P-switch, leaf, frog suit, empty | all but the vine (`case 7: vine block (not yet)`) | missing (the vine) | - |
| B34 | SMB3: hidden blocks (invisible ? blocks, 1-ups) from below only | not implemented: no hidden block tiles handled | not checked | - |
| B35 | SMB3: the change is kept through a pipe and back; a restart resets it | `blocks_reset` at a level start; kept through pipes (CHANGELOG 134) | done | CHANGELOG 134 |
| B36 | SMB3's score and coins in its status bar | `SG`, `coin_get` | done | - |
| P-switch | SMB3: stood on, it presses; coins and bricks swap for $80 ... | `pswitch_stomp` by any player's feet; kept through pipes | done | CHANGELOG 134 |
| white block | SMB3: crouch 4 s on a white block - behind the scenes; enemies can't touch you | `white_blocks`, `wb_hidden` (projectiles: see the Piranha and brother records) | done | CHANGELOG 128 |
| spikes | SMB3: in a tileset with spikes (SpikesEnable: fortress $E2/$E3, pipe maze $0C/$0D, desert $7D/$7E) one at the head or under either foot - Player_GetHurt; NSMBW: its spikes damage the same way (its own flashing) | `spikes_frame` (head, both feet; not a star or a flashing player) -> `pl_hurt` | done | 1-Fortress's spike room (CHANGELOG 186) |
| spike ceiling | SMB3: AutoScroll_SpikeCeiling moves everything above the floor partition down and up | the rows above the floor line drawn and collided `as_spike_shift` lower (`smb3_stage_unit`); a player under the descending ceiling is pushed by NSMBW's collision (crushed if no room) | done | CHANGELOG 186 |
