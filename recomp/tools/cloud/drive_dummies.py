#!/usr/bin/env python3
"""drive_dummies.py <log> <btnfile>: the dummies tool (env DUMMIES="3 bot") + title -> Multiplayer -> who's playing (P1 guest; the dummies ready themselves) -> Local -> game select -> the character select (P1: 2, 2; the dummies pick themselves) -> on, into the first level (2s)."""
import sys, time, os, subprocess
log, bf = sys.argv[1], sys.argv[2]
def put(m): open(bf + ".tmp", "w").write("%x" % m); os.replace(bf + ".tmp", bf)
def press(m, dur=2, gap=3): put(m); time.sleep(dur); put(0); time.sleep(gap)
def txt():
    try: return open(log, errors="replace").read()
    except FileNotFoundError: return ""
def dump(): open(os.environ.get("RT_DUMP_REQ", "/tmp/dumpreq"), "w").close(); time.sleep(2)
def until(sign, act, tries=8):
    for i in range(tries):
        if sign in txt(): return True
        act(); time.sleep(3)
    return sign in txt()
put(0)
while "PressButtonExitWait" not in txt(): time.sleep(1)
n, mode = os.environ.get("DUMMIES", "3 bot").split()
tool = subprocess.Popen(["/home/claude/nsmbw_dummies", n, mode, os.environ.get("RT_DUMMY_PORT", "41795")], stdout=open(log + ".tool", "w"), stderr=subprocess.STDOUT)
time.sleep(3)
time.sleep(2); press(0x100, 1, 4)
press(0x1); time.sleep(2); press(0x100); time.sleep(4)
print("who's playing?", "who's playing (" in txt(), flush=True)
until("P1 choosing (guest)", lambda: press(0x8))
until("P1 ready", lambda: press(0x100))
print("P1 ready", flush=True); time.sleep(2); dump()
until("player slot 1", lambda: press(0x100))
time.sleep(3); press(0x100)
until("Game Select (multiplayer)", lambda: time.sleep(1), 10); print("game select", flush=True); time.sleep(3)
until("character select (", lambda: press(0x100), 12)
print("character select:", "character select (" in txt(), flush=True); time.sleep(6); dump()
for i in range(2): press(0x100, 2, 4)
dump(); time.sleep(10); dump()
for i in range(int(os.environ.get("ON", "6"))): press(0x100, 1, 5); dump()
hold = int(os.environ.get("P1HOLD", "0"), 16)
t_end = time.time() + int(os.environ.get("PLAY", "40"))
while time.time() < t_end:
    put(hold); time.sleep(2.5); dump()
put(0)
if os.environ.get("KILL"):
    tool.kill(); tool.wait()
    for i in range(10): dump(); time.sleep(3)
else: tool.terminate(); tool.wait()
for i in range(3): dump(); time.sleep(3)
print("done", flush=True)
