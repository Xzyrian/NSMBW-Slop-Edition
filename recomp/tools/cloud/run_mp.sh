#!/bin/sh
# run_stage.sh <dumpdir> <log> "<stage script>"  (drive.py: menus by log events, then the script in
# game frames; the run ends ${TAIL:-30} s after the script)
D=$1; LOG=$2; SCRIPT=$3
mkdir -p $D; rm -f $LOG
B=/tmp/btn.$$; F=/tmp/frame.$$; echo 0 > $B; echo 0 > /tmp/gc.$$
cd /home/claude/w/recomp
[ -z "$MAP" ] && export SMB3_STAGE_NO_MAP=1
[ -z "$SAVE" ] && export SMB3_MAP_NO_SAVE=1
export RT_UPDATE=0   # (no update check in tests: an update would install over the test copy and restart it)
RT_GC_FILE=${GC:+/tmp/gc.$$} RT_DUMP_REQ=/tmp/dumpreq.$$ RT_AUTOPRESS_FILE=$B RT_FRAME_FILE=$F RT_DUMP_DIR=$D RT_DUMP_FROM=${FROM:-2500} RT_DUMP_EVERY=${EVERY:-30} \
timeout ${TMO:-1500} stdbuf -oL -eL /home/claude/nsmbw_linux . /home/claude/w/game/disc > $LOG 2>&1 &
EMU=$!
GCFILE=${GC:+/tmp/gc.$$} FRAMEFILE=$F RT_DUMP_REQ=/tmp/dumpreq.$$ python3 /home/claude/drive_mp.py $LOG $B > $LOG.drive 2>&1
sleep ${TAIL:-30}
kill $EMU 2>/dev/null; pkill -P $EMU 2>/dev/null; sleep 1; pkill -f "nsmbw_linux.*" -P $EMU 2>/dev/null
echo done >> $LOG.drive
