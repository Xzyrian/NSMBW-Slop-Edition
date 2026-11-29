# Cloud test scripts (Claude's Linux sessions)

The scripts the cloud sessions use to build and test the game without a screen. They assume this
layout in the session (copy them to /home/claude):

- `/home/claude/w/` - the repo's working tree (recomp, SMB3Disassembly, SMWDisassembly,
  SMB1Disassembly), plus `w/game/disc` - the game files (not in the repo: staged from the user's
  machine, `_xfer_i2/game.tar.zst`, unpacked there). The ROMs (`smb3.nes`, `SMBBase.nes`) are
  staged from the user's folder the same way; they're never committed.
- `build_rt.sh` - builds `/home/claude/nsmbw_linux` (needs the generated `recomp/out/` and
  `SMB3Disassembly/out/` sources: `recomp/build.py`'s generate steps, or the user's machine's
  `src.tar.zst`).
- `run_stage.sh DIR LOG "script"` - runs the game headless through the menus (`drive.py`) into
  the SMB3 stage, then plays the script: `frames:hexmask` pairs (Wii Remote sideways: 4 right,
  8 left, 100 the 2 button, 200 the 1 button, 800 A; `S` takes a shot). Env: MAP=1 for SMB3's
  map, FROM / EVERY frame dumps, TMO seconds, TAIL. Test switches are listed in CHANGELOG
  entries (SMB3_MAP_TEST_AT, SMB3_MAP_TEST_WORLD, SMB3_TEST_GIVE, ...).
- `run_wm.sh` (NSMBW's world map), `run_menu.sh` (the title and menus).

Committing from a cloud session: the user's machine can't push, the cloud can. Commit on the
machine, `git bundle create _xfer_i2/push.bundle <origin/main>..main`, stage it to the cloud,
fetch it into a clone and push, then `git update-ref refs/remotes/origin/main <sha>` on the
machine. See CHANGELOG 143-150.

Fresh session notes (CHANGELOG 153): `src.tar.zst` has `recomp/orig`, `mod`, `linked` but no
generated `out/`. Copy those three in (don't overwrite newer repo files), then run `build.py`'s
`generate()` and `../SMB3Disassembly/tools/build_smb3.py`, `tools/smb1_embed.py`,
`../SMWDisassembly/tools/build_smw.py`. Those need NESASM (github.com/camsaul/nesasm,
`make` in `source/`) and Asar 1.91 (github.com/RPGHacker/asar, tag v1.91, cmake `src`), passed as
`NESASM=` and `ASAR=`. The tarballs are zstd: if `zstd` is missing, use Python's `zstandard`. The
first `build_rt.sh` takes ~25 minutes on 2 cores; the SMW banks are the slow part.
