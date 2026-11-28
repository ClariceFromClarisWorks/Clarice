"""Build private runtime-phase probes; installed/release utility objects untouched."""
from pathlib import Path
import shutil,subprocess
r=Path.cwd();w=r/'work/startup-runtime';w.mkdir(exist_ok=True)
s=(r/'src/ports/runtime.c').read_text().replace('exit_status=cleaning=write_failed=0;','cli_port_stats(0xffffffffUL,11);\n exit_status=cleaning=write_failed=0;').replace('exit_status=upstream_main(argc,argv);','cli_port_stats(0xffffffffUL,12);\n   exit_status=upstream_main(argc,argv);').replace('cleaning=1;','cli_port_stats(0xffffffffUL,13);\n cleaning=1;')
(w/'runtime.c').write_text(s)
base=r.parent/'Clarice-Main-SelfUpdate-Merge/work/build'
for name in ['pipelines','awk']:
 d=w/name;d.mkdir(exist_ok=True)
 for p in (base/name).glob('*.o'):shutil.copyfile(p,d/p.name)
cmd='''cd /src
m68k-apple-macos-gcc -m68000 -Os -ffunction-sections -fdata-sections -Isrc/ports -DCLARICE_DD_RUNTIME -c work/startup-runtime/runtime.c -o work/startup-runtime/pipelines/runtime.o
m68k-apple-macos-ld -r --gc-sections -u clarice_main work/startup-runtime/pipelines/basename.o work/startup-runtime/pipelines/eprintf.o work/startup-runtime/pipelines/fshut.o work/startup-runtime/pipelines/path-names.o work/startup-runtime/pipelines/runtime.o $(m68k-apple-macos-gcc -print-libgcc-file-name) -o work/startup-runtime/basename.o
m68k-apple-macos-gcc -m68000 -Os -ffunction-sections -fdata-sections -Isrc/ports -DPORT_AWK -c work/startup-runtime/runtime.c -o work/startup-runtime/awk/runtime.o
m68k-apple-macos-ld -r --gc-sections -u clarice_main work/startup-runtime/awk/*.o $(m68k-apple-macos-gcc -print-file-name=libm.a) $(m68k-apple-macos-gcc -print-libgcc-file-name) -o work/startup-runtime/awk.o
'''
subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(r)+':/src','ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c','sh','-ec',cmd],check=True)
for name in ('basename','awk'):subprocess.run(['python3','scripts/pack-command.py',str(w/(name+'.o')),str(w/(name+'.clx')),'--runtime','1.11'],check=True)
