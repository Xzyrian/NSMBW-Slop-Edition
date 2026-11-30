# Interaction records: the SMB3 stage

One record per object, in the format of `../INTERACTIONS.md` section 6. The first audit was on
2026-11-28 (CHANGELOG 147), against the code at 8cefb23. It was done by reading the code against
the checklist and SMB3's disassembly, plus one test: a Fire player against a Goomba in 1-1.

| Record | Objects |
|---|---|
| `_shared_smb3_objects.md` | every row the objects share: SMB3's object engine and box test (sections 4.1 and 5) |
| `goomba.md` | $72 |
| `troopas.md` | $6C, $6D, $6E |
| `paragoombas.md` | $73, $74 and the Micro-Goombas |
| `piranha_plants.md` | $A0, $A4, $A6 and their fireballs |
| `brothers.md` | $81, $82, $86, $87, hammers, boomerangs |
| `goal_card.md` | $41 |
| `toad_house_and_chests.md` | Toad $34, the Toad House chests, the treasure box $52 |
| `platforms.md` | the log platforms $26-$44 |
| `fortress.md` | Podoboo $9E, Rotodiscs $5A / $5B, Dry Bones $3F, Boom Boom $4B and his (?) ball $4A |
| `blocks.md` | ? blocks, bricks, note blocks, the P-switch, white blocks (section 4.2) |
| `items.md` | the power-ups (section 4.3) and the players' fireballs (4.5) |

## What the audit found

Missing (GitHub issues filed 2026-11-28, CHANGELOG 147):
1. ~~**Player fireballs pass through every SMB3 enemy (E10, R01)** - #56.~~ Fixed, CHANGELOG 150. NSMBW's fireballs aren't seen
   by SMB3's objects. SMB3's own rule (PlayerProj_HitObject) is that one fireball kills every
   enemy in World 1. Tested: a Fire player's fireballs went through a Goomba, which then hurt
   him.
2. ~~**The goal card doesn't do all of ObjHit_EndLevelCard (E37)** - #57.~~ Fixed, CHANGELOG 154. No coin pops out of each
   enemy. Hammers, boomerangs and Micro-Goombas stay. The star and the P-switch run on.
3. **One power-up per player (B31)** is an agreed exception (rule 6) that isn't built: still one
   item - #58.
4. **The world doesn't stop (G02)** - #59. SMB3's objects move during NSMBW's power-up freeze and a
   death.
5. **Several players on one enemy (E07, E60)** - #61: one Timer2 per object, so a second player
   stomping on the same frame passes through.
6. **Projectiles and hidden players (E56)** - #62: Piranha fireballs, hammers and boomerangs hit
   players behind a white block or in a pipe. Nobody is safe off screen.
7. **Items (I04, I05, I07, B22)** - #60: items don't follow slopes, don't hop when their block is
   bumped, and are deleted only off the level, not off the screen.
8. **The propeller drill hits no blocks (B06)** - #63.
9. **The Toad House's random chest uses C's `rand()` (G07)** - noted on #46, so it isn't the same after a save
   state or in online play.
10. Later worlds: lava and quicksand for objects, water (E38, E67, E68), Heavy and Fire Brothers,
    the vine block (B33) - #64.
11. ~~Mini's stomp box is small Mario's (E02) - in #55.~~ Fixed, CHANGELOG 153.

Done (#55, CHANGELOG 153, rule (a) - NSMBW's own enemy's outcome): Mini's stomp, spin jump,
ground pound, propeller drill, ice balls (frozen into a block), a thrown player, the Penguin's
slide (E02, E03, E11, E16, E18, E19, E22). Not run yet: a frozen Piranha or brother, a fireball
melting the ice.

Not checked: rows that need a scenario (stacks, carried players, platforms under riders as they
leave the screen, layering, save states). Nearly every row lacks a headless scenario (G10).
