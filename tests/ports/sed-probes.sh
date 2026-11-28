#!/bin/sh
set -eu
mkdir -p work/sed-qual
python3 - <<'PY'
from pathlib import Path
p=Path('work/build/ports/sed.c')
s=p.read_text()
for n,padding in [('regular',''),('padding','char extra[16];')]:
 out=Path('work/sed-qual')/(n+'.c')
 out.write_text(s.replace('String        repl;',padding+' String        repl;')+'\nchar size_of_command[sizeof(Cmd)];\n')
PY
python3 - <<'PY'
from pathlib import Path
import subprocess
p=Path('scripts/build-ports.sh').read_text().splitlines()
cmd=[s for s in p if s.startswith('flags=') or ' -c work/build/ports/sed.c ' in s or s.startswith('m68k-apple-macos-ld') and s.endswith('/sed.o')]
commands=[cmd[0]]
for variant in ('regular','padding'):
 commands += [cmd[1].replace('work/build/ports/sed.c','work/sed-qual/'+variant+'.c').replace('work/build/ports/sed.o','work/sed-qual/'+variant+'.o').replace(' -c ', ' -I/src/work/build/ports -c '),
              'm68k-apple-macos-nm -S work/sed-qual/'+variant+'.o | grep size_of_command']
commands += [cmd[2].replace('work/build/ports/sed.o','work/sed-qual/padding.o').replace('-o work/build/sed.o','-o work/sed-qual/padded.o'),
             'm68k-apple-macos-gcc -m68000 -Os -c tests/ports/sed-latency.c -o work/sed-qual/latency.o']
subprocess.run(['docker','run','--rm','--network','none','--pull','never','--platform','linux/amd64','-v',str(Path.cwd())+':/src','-w','/src','ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c','sh','-ec','\n'.join(commands)],check=True)
PY
python3 scripts/pack-command.py work/sed-qual/padded.o work/sed-qual/padded
python3 scripts/pack-command.py work/sed-qual/latency.o work/sed-qual/latency --runtime 1.11
