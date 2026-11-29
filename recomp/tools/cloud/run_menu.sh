#!/bin/sh
# boot; after the title is up (+DELAY s), N presses of 2 (BTN), one every 4 s; then idle; audio dumped
D=$1; LOG=$2; N=${3:-1}
mkdir -p $D; rm -f $LOG
B=/tmp/btn.$$; echo 0 > $B
cd /home/claude/w/recomp
RT_AUTOPRESS_FILE=$B RT_DUMP_DIR=$D RT_DUMP_FROM=0 RT_DUMP_EVERY=${EVERY:-300} RT_AUDIO_DUMP=$D/audio.raw \
timeout ${TMO:-200} stdbuf -oL -eL /home/claude/nsmbw_linux . /home/claude/w/game/disc > $LOG 2>&1 &
EMU=$!
t=0; while ! grep -q "title layout" $LOG 2>/dev/null && [ $t -lt 300 ]; do sleep 1; t=$((t+1)); done
sleep ${DELAY:-12}
echo "presses at $(date +%s)" > $LOG.drive
i=0; while [ $i -lt $N ]; do echo ${BTN:-100} > $B; sleep 0.5; echo 0 > $B; sleep 4; i=$((i+1)); done
wait $EMU
