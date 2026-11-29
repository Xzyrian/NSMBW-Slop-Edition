# SMB3's items: mushroom, Fire Flower, Super Leaf, Starman, 1-up, Frog suit (host: SMB3 ObjNorm_PUpMush / _FireFlower / _SuperLeaf / _StarOrSuit, ObjHit_*; NSMBW reference: daEnItem_c)
Collision: own (`items_touch`: the item's 16 x 16 against the player's box). The pick-up's
outcome is the character's (rule 1): NSMBW's `ChangePowerupWithAnimation`. Audited 2026-11-28,
code at 8cefb23, by reading. Section 4.3 rows.

| ID | Reference does | We do | Status | Tested in |
|---|---|---|---|---|
| I01 | SMB3 decides the item (small: a mushroom from a flower / leaf block); the character decides the change. Mini / Propeller / Penguin / Ice players (from NSMBW's save) take SMB3 items too | mushroom: small or Mini -> Super; flower: Fire; leaf: Raccoon (NSMBW's change, or SMB3's poof for Retro Mario); star; Frog; 1000 points | done | CHANGELOG 129-130 |
| I02 | picked up while carrying a player, being carried, on Yoshi | the carrier's box only; a carried player's box isn't tested | not checked | - |
| I03 | not during a demo, in a bubble, dying (CHANGELOG 132); two players at once: the first | `items_touch` checks demo, flags 4 and 53; the loop takes it once | done | CHANGELOG 132 |
| I04 | SMB3: Object_Move with the world - walls, floors, slopes in slope levels | `obj_move`: tile classes only. In a slope level a slope tile is a solid square to an item | missing (slopes) | - |
| I05 | SMB3: an item on a bumped block hops | not bumped | missing | - |
| I06 | out of a block hit from above (B05) | done in `hit_block` / `bump_start` | done | CHANGELOG 128 |
| I07 | SMB3: Object_DeleteOffScreen - gone when it leaves the screen | gone only when it leaves the **level** | missing | - |
| I08 | the stock item / SMB3's inventory items (P-Wing, Tanooki, Hammer suit...) used on the map | SMB3's inventory fills (chests, battles); its items can't be used on the map yet | missing (map feature) | - |
| power-up stop | SMB3: Player_HaltGame while the Player changes; NSMBW: the world stops | objects keep moving (shared G02) | missing (shared) | - |
| player fireballs | **R01**: NSMBW's fireballs (Fire suit from SMB3's flower) against SMB3's enemies | pass through every SMB3 enemy (shared E10) | **missing** | fireball test, CHANGELOG 147 |
| R02-R05 | NSMBW's own projectile rules (blocks, walls, other players, counts) | NSMBW's, unchanged; SMB3's tiles are NSMBW tiles to them | done (by NSMBW) | - |
