#!/bin/sh
D=$1; LOG=$2; SCRIPT=$3
mkdir -p $D; rm -f $LOG
B=/tmp/btn.$$; F=/tmp/frame.$$; echo 0 > $B
cd /home/claude/w/recomp
RT_AUTOPRESS_FILE=$B RT_FRAME_FILE=$F RT_DUMP_DIR=$D RT_DUMP_FROM=${FROM:-2500} RT_DUMP_EVERY=${EVERY:-30} \
timeout ${TMO:-1500} stdbuf -oL -eL /home/claude/nsmbw_linux . /home/claude/w/game/disc > $LOG 2>&1 &
EMU=$!
FRAMEFILE=$F python3 /home/claude/drive_wm.py $LOG $B "$SCRIPT" > $LOG.drive 2>&1
sleep ${TAIL:-30}
kill $EMU 2>/dev/null; pkill -P $EMU 2>/dev/null
echo done >> $LOG.drive
