from pathlib import Path
import subprocess
r=Path.cwd();image='ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c';out=r/'outputs/performance-rollup-1984'
cmd='m68k-apple-macos-gcc -m68000 -Os -ffunction-sections -fdata-sections -Wno-multichar -Isrc/vendor/mrsh/include -fstack-usage -c src/shell.c -o work/rollup-frames.o'
subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(r)+':/src','-w','/src',image,'sh','-ec',cmd],check=True)
(out/'frames.su').write_bytes((r/'work/rollup-frames.su').read_bytes())
