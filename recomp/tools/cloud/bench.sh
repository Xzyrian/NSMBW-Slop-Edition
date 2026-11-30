#!/bin/sh
# bench.sh <binary> <input-file> <seconds> <outprefix> [extra env...]
# Deterministic, unpaced, null renderer: how many video fields the game runs in <seconds> of
# wall time (game-thread throughput) + the memory hash per field (behaviour check).
BIN=$1; IN=$2; SEC=$3; OUT=$4; shift 4
R=/tmp/benchroot.$$; rm -rf $R; mkdir -p $R
for f in mod orig ui settings.ini wiimotes.ini profiles.json online.ini; do ln -s /home/claude/w/game/$f $R/$f 2>/dev/null; done
rm -f $R/settings.ini; cp /home/claude/w/game/settings.ini $R/
cp -r /home/claude/w/game/nand $R/nand
[ -n "$SCALE" ] && sed -i "s/^render_scale = .*/render_scale = $SCALE/" $R/settings.ini
sed -i 's/^update_check = .*/update_check = 0/; s/^discord_presence = .*/discord_presence = 0/' $R/settings.ini
cd $R
env NSMBW_RENDERER=${RENDER:-null} RT_DETERMINISTIC=1 RT_DET_UNPACED=1 RT_BOOT_KEYBOARD=0 RT_AUTOPRESS_FRAMES=1 RT_UPDATE=0 \
    ${NOHASH:+RT_NOHASH=1} $( [ -z "$NOHASH" ] && echo RT_DET_HASH_LIVE=1 RT_DET_HASH=$OUT.hash ) RT_AUTOPRESS="$(cat $IN)" "$@" \
    timeout -s INT $SEC $BIN . /home/claude/w/game/disc > $OUT.log 2>&1
[ -f $R/nsmbw_profile.txt ] && cp $R/nsmbw_profile.txt $OUT.prof
echo "$OUT: $(grep -c "" $OUT.hash 2>/dev/null) hashed fields; frames presented: $(grep -o "\[gx\] frame [0-9]*" $OUT.log | tail -1)"
cd /; rm -rf $R
