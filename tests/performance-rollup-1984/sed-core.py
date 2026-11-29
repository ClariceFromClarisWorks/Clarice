"""Same installed sed, baseline/candidate ordinary Core, exact output and guest ticks."""
from pathlib import Path
import subprocess,runpy,time,sys,re
r=Path.cwd();label,build=sys.argv[1:];d=r/'work'/label;d.mkdir();m=r.parent/'Clarice-Main-SelfUpdate-Merge';out=r/'outputs/performance-rollup-1984'
for src,dst in [(m/'work/managed-1983/base.hda',d/'system.hda'),(m/'work/managed-1983/newB.hda',d/'other.hda')]:subprocess.run(['cp','-c',src,dst],check=True)
media=runpy.run_path('tests/terminal-phase2/media.py');hfs=media['hfs'];loc='/src/work/'+label+'/'
(d/'sed').write_bytes((m/'work/build/sed.clx').read_bytes())
assert (d/'sed').stat().st_size==66992
(d/'input').write_bytes(b'alpha 12 beta 3\n'*512)
(d/'script').write_text("for i in 1 2 3; do time sed 's/alpha/delta/g' /tmp/rc8 >/tmp/sedliteral; echo literal:$?; status runtime; time sed 's/\\(alpha\\)/[\\1]/g' /tmp/rc8 >/tmp/sedregex; echo regex:$?; status runtime; done\necho SED-CORE-END\n")
(d/'profile').write_text('sh /tmp/sedcore >/tmp/sedcore-results 2>&1\n')
hfs(d/'system.hda',[f'hcopy -m /src/work/{build}/Clarice.bin :Clarice',f'hcopy -r {loc}sed ":System Folder:Clarice Data:bin:sed"',f'hcopy -r {loc}profile ":System Folder:Clarice Data:etc:profile"',f'hcopy -r {loc}script ":System Folder:Clarice Data:tmp:sedcore"',f'hcopy -r {loc}input ":System Folder:Clarice Data:tmp:rc8"'])
g=subprocess.Popen([str(m/'work/managed-1983/net'),'/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM',str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'))
def cmd(s):g.stdin.write(s+'\n');g.stdin.flush();g.stdout.readline()
try:
 time.sleep(4)
 for s in ('speed video','click 365 107 1','down 55','down 31','up 31','up 55','speed fast'):cmd(s)
 for i in range(300):
  if b'\nSED-CORE-END\n' in (d/'system.hda').read_bytes():break
  if g.poll()!=None:raise RuntimeError('guest stopped')
  time.sleep(.5)
 else:raise RuntimeError('timeout')
 for s in ('speed video','down 55','down 12','up 12','up 55'):cmd(s)
 time.sleep(1)
finally:
 if g.poll()==None:cmd('quit');g.wait(timeout=8)
hfs(d/'system.hda',[f'hcopy -r ":System Folder:Clarice Data:tmp:{name}" {loc}{name}' for name in ('sedcore-results','sedliteral','sedregex')])
s=(d/'sedcore-results').read_text();assert s.count('literal:0\n')==s.count('regex:0\n')==3 and s.count('remaining=0')==6
assert (d/'sedliteral').read_bytes()==b'delta 12 beta 3\n'*512
assert (d/'sedregex').read_bytes()==b'[alpha] 12 beta 3\n'*512
(out/(label+'.txt')).write_text(s);print('PASS six ordinary installed sed invocations, exact literal/regex outputs and zero owned remaining')
