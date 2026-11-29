#!/bin/sh
# Linux build of the runtime (mirrors recomp/build_linux_clang.sh without its generate steps)
set -e
cd /home/claude/w/recomp
ZCC="python3 -m ziglang cc -target x86_64-linux-gnu"
FLAGS="-std=gnu11 -O1 -g0 -w -fno-stack-protector -fcf-protection=none -Iruntime -Iout -I../SMB3Disassembly/port -I../SMB3Disassembly/out -I../SMWDisassembly/port -I../SMWDisassembly/out"
mkdir -p out/objclang
for i in ../SMB3Disassembly/port/*.inc; do [ "$i" -nt out/objclang/smb3_stage.c.o ] && touch ../SMB3Disassembly/port/smb3_stage.c; done; true
python3 tools/version_header.py >/dev/null 2>&1 || true
{ for f in out/recomp_*.c; do echo "$f"; done
  for f in $(python3 -c "import re,ast;s=open('build.py').read();print(' '.join(ast.literal_eval(re.search(r'RUNTIME = (\[.*?\])',s,re.S).group(1))).replace('rt_plat_win','rt_plat_linux'))"); do echo runtime/$f.c; done
  for f in $(python3 -c "import re,ast;s=open('build.py').read();print(' '.join(ast.literal_eval(re.search(r'SMB3 = (\[.*?\])',s,re.S).group(1))))"); do echo ../SMB3Disassembly/port/$f.c; done
  for f in ../SMB3Disassembly/out/smb3_*.c; do echo "$f"; done
  for f in $(python3 -c "import re,ast;s=open('build.py').read();print(' '.join(ast.literal_eval(re.search(r'SMW = (\[.*?\])',s,re.S).group(1))))"); do echo ../SMWDisassembly/port/$f.c; done
  for f in ../SMWDisassembly/out/smw_*.c; do echo "$f"; done; echo out/smb1_rom.c; } | while read f; do
    o=out/objclang/$(basename $f).o; [ -f "$o" ] && [ "$o" -nt "$f" ] && continue; echo "$f"; done | \
  xargs -r -P 4 -I{} sh -c "$ZCC $FLAGS -c {} -o out/objclang/\$(basename {}).o || { echo FAILED {}; exit 1; }"
rm -f out/objclang/smb1_physics.c.o out/objclang/smb1_physics.o
$ZCC out/objclang/*.o -lm -lpthread -ldl -o /home/claude/nsmbw_linux
echo BUILT
