from pathlib import Path
import subprocess
r=Path.cwd();pairs={'src/module.inc':'work/deep-module-before.inc','src/shell.c':'work/deep-shell-before.c','src/sh.inc':'work/deep-sh-before.inc','src/clx-record.inc':'work/deep-record-before.inc'};saved={p:(r/p).read_bytes() for p in pairs}
image='ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c'
try:
 for label in ['after','before']:
  if label=='before':
   for p,q in pairs.items():(r/p).write_bytes((r/q).read_bytes())
  cmd='cd /src\nm68k-apple-macos-gcc -m68000 -Os -ffunction-sections -fdata-sections -Wno-multichar -Isrc/vendor/mrsh/include -fstack-usage -c src/shell.c -o work/command-startup-deep/stack-'+label+'.o'
  subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(r)+':/src',image,'sh','-ec',cmd],check=True)
  p=r/'work/command-startup-deep'/('stack-'+label+'.su');(r/'outputs/command-startup-deep'/p.name).write_bytes(p.read_bytes())
finally:
 for p,b in saved.items():(r/p).write_bytes(b)
