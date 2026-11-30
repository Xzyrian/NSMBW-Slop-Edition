#!/bin/sh
# run_mp_wm.sh <dumpdir> <log>: Multiplayer > the character select with a fake real Wii Remote as player 2 (drive_mp_wm.py; copy it to /home/claude)
D=$1; LOG=$2; SCRIPT=$3
mkdir -p $D; rm -f $LOG
B=/tmp/btn.$$; F=/tmp/frame.$$; echo 0 > $B; echo 0 > /tmp/wm.$$
cd /home/claude/w/recomp
[ -z "$MAP" ] && export SMB3_STAGE_NO_MAP=1
[ -z "$SAVE" ] && export SMB3_MAP_NO_SAVE=1
export RT_UPDATE=0   # (no update check in tests: an update would install over the test copy and restart it)
RT_FAKE_WM=1 RT_BTN_TRACE=1 RT_FAKE_WM_FILE=/tmp/wm.$$ RT_DUMP_REQ=/tmp/dumpreq.$$ RT_AUTOPRESS_FILE=$B RT_FRAME_FILE=$F RT_DUMP_DIR=$D RT_DUMP_FROM=${FROM:-2500} RT_DUMP_EVERY=${EVERY:-30} \
timeout ${TMO:-1500} stdbuf -oL -eL /home/claude/nsmbw_linux . /home/claude/w/game/disc > $LOG 2>&1 &
EMU=$!
WMFILE=/tmp/wm.$$ FRAMEFILE=$F RT_DUMP_REQ=/tmp/dumpreq.$$ python3 /home/claude/drive_mp_wm.py $LOG $B > $LOG.drive 2>&1
sleep ${TAIL:-30}
kill $EMU 2>/dev/null; pkill -P $EMU 2>/dev/null; sleep 1; pkill -f "nsmbw_linux.*" -P $EMU 2>/dev/null
echo done >> $LOG.drive
