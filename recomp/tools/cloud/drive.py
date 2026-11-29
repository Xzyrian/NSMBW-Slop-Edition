#!/usr/bin/env python3
"""drive.py <log> <btnfile> <stage-script> : presses through the menus by watching the log, then
the stage script: "frames:hexmask frames:hexmask ..." (game frames, from the stage's placement)."""
import sys, time, re, os
log, bf, script = sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else ""
def put(m):
    import os
    open(bf + ".tmp", "w").write("%x" % m); os.replace(bf + ".tmp", bf)   # (atomic: a reader never sees it empty)
def press(m, dur=3, gap=3): put(m); time.sleep(dur); put(0); time.sleep(gap)
put(0)
# the title: pressed until the game select comes (the title's demo may come first)
while True:
    try: txt = open(log, errors="replace").read()
    except FileNotFoundError: txt = ""
    if "Game Select (singleplayer)" in txt: break
    if "PressButtonExitWait" in txt:
        press(0x100, 1, 4)
        if os.environ.get("TITLE_DELAY") and "tdemo] camera runs on" in open(log, errors="replace").read(): time.sleep(float(os.environ["TITLE_DELAY"]))   # (testing: wait on the title's list)
    else: time.sleep(1)
print("title done", flush=True)
steps = [ ("Game Select (singleplayer)", [None] + [0x4] * int(os.environ.get("GAME_DOWN", "1")) + [0x100]),
         ("File Select ready", [0x800]), ("character select (", [0x100]), ("ButtonSelect", [0x100])]
nexts = ["File Select ready", os.environ.get("FILE_SIGN", "SMB3 file"), "HitAnimeEndWait", os.environ.get("PLACED_SIGN", "placed at")]   # (each step pressed again until the next sign)
pos = 0; si = 0; done_menus = False
def frame_now(txt):
    m = re.findall(r"\[gx\] frame (\d+)", txt); return int(m[-1]) if m else 0
while True:
    try: txt = open(log, errors="replace").read()
    except FileNotFoundError: time.sleep(1); continue
    if si < len(steps):
        key, acts = steps[si]
        if key in txt[pos:]:
            pos = txt.index(key, pos) + len(key); time.sleep(4)
            while True:
                for a in acts:
                    if a is None: time.sleep(3)
                    else: press(a)
                time.sleep(6)
                if nexts[si] in open(log, errors="replace").read()[pos:]: break
                acts = [a for a in acts if a != 0x4 and a is not None]
            print("step", key, flush=True); si += 1
        else: time.sleep(1)
        continue
    if "SMB3 1-1 placed" in txt or "SMB3 map placed" in txt or "SMB3 level placed" in txt or os.environ.get("PLACED_SIGN", "@@") in txt:
        print("placed", flush=True)
        def frame():
            try: return int(open(__import__("os").environ.get("FRAMEFILE", "/tmp/frame")).read().strip() or 0)
            except Exception: return 0
        t = frame()
        for tok in script.split():                 # (game frames, from the frame file)
            n, m = tok.split(":")
            if m == "S":                               # (a shot: the frame dumped - RT_DUMP_REQ)
                open(os.environ.get("RT_DUMP_REQ", "/tmp/dumpreq"), "w").close(); t += int(n)
            else: put(int(m, 16)); t += int(n)
            while frame() < t: time.sleep(0.02)
        put(0); print("script done", flush=True); break
    time.sleep(1)
