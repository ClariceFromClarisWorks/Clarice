from pathlib import Path
import subprocess,sys,time,re,os
r=Path.cwd()
d=r/'work/terminal-phase2'/sys.argv[1]
rom='/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM'
g=subprocess.Popen([os.environ['P2_SNOW_CONTROLS'],rom,str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'))
def send(s):
 g.stdin.write(s+'\n');g.stdin.flush()
 if g.stdout.readline().strip()!='ok' and s!='quit':raise RuntimeError('Snow stopped: '+s)
def shot(s):
 send('frame '+str(d/(s+'.ppm')))
 subprocess.run(['sips','-s','format','png',str(d/(s+'.ppm')),'--out',str(d/(s+'.png'))],check=True,stdout=subprocess.DEVNULL)
def chord(a,b):
 for v in ('down '+str(a),'down '+str(b),'up '+str(b),'up '+str(a)):send(v)
try:
 time.sleep(3);shot('finder');send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast')
 for i in range(300):
  if re.search(rb'FIRST-END failures=\d+',(d/'system.hda').read_bytes()):break
  time.sleep(.2)
 else:raise RuntimeError('first-command probe timeout')
 shot('complete')
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
from media import hfs
out=r/'outputs/terminal-phase2/evidence'/sys.argv[1]
out.mkdir(parents=True,exist_ok=True)
hfs(d/'system.hda',['hcopy -r ":System Folder:Clarice Data:tmp:usability.txt" /src/'+str(out.relative_to(r))+'/results.txt'])
text=(out/'results.txt').read_text();assert text.endswith('FIRST-END failures=0\n') and 'FAIL ' not in text
print(text)
