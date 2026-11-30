#!/usr/bin/env python3
"""drive_mp_wm.py (a fake real Wii Remote as player 2: RT_FAKE_WM_FILE) <log> <btnfile>: title -> Multiplayer -> who's playing (P1 + a GC controller:
Guest each) -> Local -> game select -> file select -> the character select; there the GC presses
A (join), dumps requested. GC buttons via $GCFILE (RT_GC_FILE)."""
import sys, time, os
log, bf = sys.argv[1], sys.argv[2]
gcf = os.environ.get("WMFILE")
def put(m): open(bf + ".tmp", "w").write("%x" % m); os.replace(bf + ".tmp", bf)
def gput(m):
    if gcf: open(gcf + ".tmp", "w").write("%x" % m); os.replace(gcf + ".tmp", gcf)
def press(m, dur=2, gap=3): put(m); time.sleep(dur); put(0); time.sleep(gap)
def gpress(m, dur=2, gap=3): gput(m); time.sleep(dur); gput(0); time.sleep(gap)
def txt():
    try: return open(log, errors="replace").read()
    except FileNotFoundError: return ""
def dump(): open(os.environ.get("RT_DUMP_REQ", "/tmp/dumpreq"), "w").close(); time.sleep(2)
def until(sign, act, tries=8):
    for i in range(tries):
        if sign in txt(): return True
        act(); time.sleep(3)
    return sign in txt()
put(0); gput(0)
while "PressButtonExitWait" not in txt(): time.sleep(1)
time.sleep(2); press(0x100, 1, 4)                                   # (2: the list)
press(0x1); time.sleep(2); press(0x100); time.sleep(4)             # (down: Multiplayer; 2)
print("who's playing?", "who's playing (" in txt(), flush=True)
until("P1 choosing (guest)", lambda: press(0x8))                    # (P1: Guest)
until("P1 ready", lambda: press(0x100))
print("P1 ready", flush=True); dump()
if gcf:
    until("P2 choosing (guest)", lambda: gpress(0x8), 6)            # (the remote: Guest)
    until("P2 ready", lambda: gpress(0x100), 6)
    print("remote ready:", "P2 ready" in txt(), flush=True); dump()
until("player slot 1", lambda: press(0x100))                        # (P1: continue)
time.sleep(3); press(0x100)                                         # (Local)
until("Game Select (multiplayer)", lambda: time.sleep(1), 10); print("game select", flush=True); time.sleep(3)
until("character select (", lambda: press(0x100), 12)
print("character select:", "character select (" in txt(), flush=True); time.sleep(8); dump()
if gcf:
    for i in range(3): gpress(0x100, 2, 4); dump()                  # (the remote: 2 - join, then pick)
for i in range(2): press(0x100, 2, 4)                               # (P1: 2)
dump(); time.sleep(4); dump()
print("done", flush=True)
