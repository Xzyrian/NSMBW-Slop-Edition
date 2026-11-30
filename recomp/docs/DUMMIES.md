# Dummies - artificial players

`nsmbw_dummies.exe` (built next to the game by `build.py`: `game\nsmbw_dummies.exe`) adds
artificial players to a running game, so multiplayer can be tried with one person.

## Using it

1. Start the game.
2. Start `nsmbw_dummies.exe`, pick **how many** (1-7) and a **mode**, press **Connect**.
   The status line shows which player slots the dummies took (2, 3, ...).
3. Go to **Multiplayer**. In *Who's playing?* the dummies' rows are already ready (as guests);
   ready yourself and go on. At the character select each dummy joins and picks a character
   no one else has (Luigi, then the Toads, Toadette...); pick yours and the game goes on.

Count and mode can be changed while connected. A new mode applies at once; more dummies
take the next free slots and join at the next character select. **Disconnect** (or closing the
window) takes them out. If the window is closed or crashes, the game lets them go after 3 seconds.
A dummy that leaves in the middle of a level stands still there until the level ends.

Dummies use free slots only: real controllers keep theirs, and the game has 8 player slots,
so 1 player + up to 7 dummies. Not available in an online game (its players are the session's).

## Modes

| Mode | What the dummies do |
| --- | --- |
| Idle | Nothing. They only fill a slot (for screens that need a number of players). |
| Mirror | Press what player 1 pressed, 10 frames later each (a line of followers). |
| Follow | Run after player 1. They jump at walls, gaps, when stuck, or when player 1 is above them. |
| Bot | Play the level on their own: run right and jump walls and gaps. When stuck they jump, and after a while back off and try again. They jump now and then, which sometimes clears an enemy. |

The bot reads the level's tiles (NSMBW, SMB3 and SMW stages alike) but it doesn't see enemies,
so it loses lives. It's for filling the screen and testing, not finishing levels.

## Settings

`settings.ini`: `dummy_port = 41795` (the UDP port the game listens on, on this PC only;
`0` turns it off). This is not `net_port` (online play's port). The window reads it from the
`settings.ini` next to it, so it normally needs no change. For tests, `RT_DUMMY_PORT` overrides it.

## Protocol (for other tools)

UDP text to 127.0.0.1:<port>, one command per packet:

- `NSMBWDUMMIES 1 SET <count> <idle|mirror|follow|bot>`: send it every 0.5 s while connected
  (it is also the keep-alive).
- `NSMBWDUMMIES 1 BYE`: all dummies out.

The game answers `OK <count> <slot>,<slot>...` or `ERR <text>`. The game log's lines are tagged
`[dummies]`.

On Linux the same source builds a command line:
`nsmbw_dummies <count> <mode> [port] [seconds]`.

## Later (phase 2)

- More than 8 players (the game's limit is 8 slots, online too).
- Duplicate characters past the 8 bodies, with hue-shifted textures: not needed while there
  are at most 8 players, one body each.
