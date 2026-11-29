# Toad $34, the Toad House chests, the treasure box $52 (host: SMB3 ObjNorm_Toad, ToadHouse_ChestPressB, ObjNorm_TreasureBox; NSMBW reference: the Toad House's chests, daEnTreasureBox / `daTreasureBox_c`)
Collision: own (every row by hand). Audited 2026-11-28, code at 8cefb23, by reading.

SMB3 attributes: Toad and the treasure box are OAT_FIREIMMUNITY | OAT_HITNOTKILL. Both are inert
(`obj_inert`).

## Toad and the chests (`smb3_stage_toadhouse.inc`)

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| inert | SMB3: Toad can't be hurt or carried | `obj_inert`; never in `hit_players` | done | - |
| open | SMB3: B pressed with the head or body at a chest; one chest only | `th_frame` / `th_try_open`: each player's new run press; the first opens, the rest are shut | done | CHANGELOG 127 |
| G03 | SMB3 has one Player; with 8, who gets the item | Mario's inventory, whoever opened it | done (host rule) | - |
| G07 | runs the same every time (save states, online play) | the random chest's item uses C's `rand()`, which isn't part of the saved state | **missing** | - |
| halt | SMB3: Player_HaltTick - no buttons until Toad has spoken | `th_halted` clears the keys in `smb3_stage_player_exec` | done | - |

## Treasure box $52 (battles, 1-3's tower chest: `smb3_stage_battle.inc`)

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| open | SMB3: a touch opens it; the item rises, then into the inventory (Player_GetItem) | `box_frame`: the first of 8 players to touch it | done | issue #3 test chest, CHANGELOG 143 |
| inert | SMB3: shells, the tail, a bump and fireballs pass it | `obj_inert` (issue #3) | done | CHANGELOG 143 |
| E65 | SMB3: falls, bounces (Object_DoMoveBounceConveyor) | `box_frame` | done | - |
