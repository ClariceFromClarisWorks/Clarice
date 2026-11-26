"""Extract evidence from stopped private benchmark media (or a read-only snapshot)."""
from pathlib import Path
import subprocess,os,re
root=Path.cwd()
image='ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c'
suffix=os.environ.get('BENCH_MEDIA_SUFFIX','')
assert suffix in ('','-focus')
out=root/'outputs/te32k'
if suffix:out=out/'focus'
out.mkdir(parents=True,exist_ok=True)
commands=[]
for short,engine in [('te','TE32K'),('core','Core')]:
    disk=root/'work/te32k'/f'{short}{suffix}.hda'
    r=subprocess.run(['lsof','-F','f',str(disk)],capture_output=True)
    assert r.returncode in (0,1) and not re.search(rb'^f[^\n]*[uw]$',r.stdout,re.M), 'Stop private Snow first'
    dest='/src/'+str(out.relative_to(root))
    commands.extend([f'hmount /src/work/te32k/{short}{suffix}.hda',f'hcopy -r :{engine}-results.txt {dest}/{engine}-results.txt'])
    cases=['append100_paint_each'] if suffix else ['initial24','append100_paint_each','selection','resize_reflow']
    if suffix and engine=='TE32K':cases.append('over32k')
    for case in cases:
        commands.append(f'hcopy -r :{engine}-{case}.pbm {dest}/{engine}-{case}.pbm')
    commands.append('humount')
subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(root)+':/src',image,'sh','-ec','\n'.join(commands)],check=True)
