"""Ordinary uninstrumented recursion/source-limit and ownership recovery."""
from pathlib import Path
import sys,subprocess,runpy,time,json,os,shutil,re
r=Path.cwd();label,build=sys.argv[1:];d=r/'work'/label;d.mkdir();m=r.parent/'Clarice-Main-SelfUpdate-Merge';out=r/'outputs/performance-rollup-1984'
for src,dst in [(m/'work/managed-1983/base.hda',d/'system.hda'),(m/'work/managed-1983/newB.hda',d/'other.hda')]:subprocess.run(['cp','-c',src,dst],check=True)
media=runpy.run_path('tests/terminal-phase2/media.py');hfs=media['hfs'];loc='/src/work/'+label+'/'
script='f() { f; }; f; echo function:$?\npwd\n'
script+='sh /tmp/rl0; echo source:$?\npwd\n'
script+='g() { echo \"a b\" c\\ d; }; '+('g\n'*36)+'g | cat\n'
script+='status runtime\necho LIMITS-END\n'
(d/'script').write_text(script);(d/'profile').write_text('sh /tmp/rollup-limits >/tmp/limits-results 2>&1\n')
for i in range(8):(d/f'n{i}').write_text(('true' if i==7 else f'sh /tmp/rl{i+1}')+'\n')
hfs(d/'system.hda',[f'hcopy -m /src/work/{build}/Clarice.bin :Clarice',f'hcopy -r {loc}profile ":System Folder:Clarice Data:etc:profile"',f'hcopy -r {loc}script ":System Folder:Clarice Data:tmp:rollup-limits"',*[f'hcopy -r {loc}n{i} ":System Folder:Clarice Data:tmp:rl{i}"' for i in range(8)]])
if 'single' in label:
 import struct
 data=bytearray((d/'system.hda').read_bytes());pos=96*512+0x5a;assert data[pos:pos+12]==b'\x0bMultiFinder';data[pos:pos+16]=struct.pack('16p',b'Finder');(d/'system.hda').write_bytes(data)
g=subprocess.Popen([str(m/'work/managed-1983/net'),'/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM',str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'))
def cmd(s):g.stdin.write(s+'\n');g.stdin.flush();assert g.stdout.readline().strip()=='ok' or s=='quit'
try:
 time.sleep(4)
 for s in ('speed video','click 365 107 1','down 55','down 31','up 31','up 55','speed fast'):cmd(s)
 for i in range(200):
  if b'\nLIMITS-END\n' in (d/'system.hda').read_bytes():break
  if g.poll()!=None:raise RuntimeError('guest stopped')
  time.sleep(.5)
 else:cmd('frame '+str(d/'timeout.ppm'));raise RuntimeError('limits timeout')
 cmd('speed video');cmd('down 55');cmd('down 12');cmd('up 12');cmd('up 55');time.sleep(1)
finally:
 if g.poll()==None:cmd('quit');g.wait(timeout=8)
hfs(d/'system.hda',[f'hcopy -r ":System Folder:Clarice Data:tmp:limits-results" {loc}results'])
b=(d/'results').read_bytes();assert b'function:2\n' in b and b'source:2\n' in b and b'remaining=0' in b and b.count(b'a b c d\n')==37,b
(out/(label+'.txt')).write_bytes(b);print('PASS ordinary native function/source limits, post-error pwd,37 function reuses/pipeline,zero owned remaining')
