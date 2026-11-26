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
if __name__=='__main__':
 try:
  time.sleep(3);shot('finder');send('speed video');send('click 409 226 2');time.sleep(.3);send('click 237 198 1');chord(55,31);send('speed fast')
  time.sleep(2);shot('launch')
  for i in range(1200):
   if re.search(rb'largest-end=\d+\nGESTURE waiting for host\n',(d/'system.hda').read_bytes()):break
   if i in (40,140):shot('running'+str(i))
   time.sleep(.12)
  else:raise RuntimeError('no guest-ready marker')
  send('speed video');time.sleep(.5);shot('ready');print('ready',flush=True)
  if len(sys.argv)>2:
   input('continue with gestures: ')
  def menu_band(name):
   pixels=(d/(name+'.ppm')).read_bytes().split(b'\n',3)[3]
   return b''.join(pixels[(y*512+100)*3:(y*512+215)*3] for y in range(3,17))
  def expect_menu(name,finder):
   for _ in range(12):
    shot(name)
    if (menu_band(name)==menu_band('finder'))==finder:return
    time.sleep(.2)
   raise RuntimeError('unexpected menu: '+name)
  def mouse(x,y):send(f'click {x} {y} 1');time.sleep(.25)
  def drag(x,y,target):
   send(f'move {x} {y}');time.sleep(.12);send('hold');time.sleep(.15)
   for frac in (0.25,0.5,0.75,1):send(f'move {x} {int(y+(target-y)*frac)}');time.sleep(.15)
   send('release');time.sleep(.5)
  for trial in range(3):
   mouse(415,48);mouse(415,283)
   drag(415,267,175);send('key 7 51');time.sleep(.35)
   mouse(489,9);expect_menu('finder-away'+str(trial),True);mouse(489,9);expect_menu('clarice-back'+str(trial),False);time.sleep(1.3)
  send('key 12');time.sleep(.5);send('speed fast')
  for i in range(100):
   if re.search(rb'GESTURE finished failures=\d+\n(?:failures=\d+ heap=\d+)',(d/'system.hda').read_bytes()):break
   time.sleep(.12)
  shot('complete')
 finally:
  if g.poll() is None:send('quit');g.wait(timeout=8)

if __name__=='__main__':
 from media import hfs
 out=r/'outputs/terminal-phase2/evidence'/sys.argv[1]
 out.mkdir(parents=True,exist_ok=True)
 hfs(d/'system.hda',['hcopy -r ":System Folder:Clarice Data:tmp:usability.txt" /src/'+str(out.relative_to(r))+'/results.txt', 'hcopy -r ":System Folder:Clarice Data:tmp:response-memory" /src/'+str(out.relative_to(r))+'/memory.txt'])
 print((out/'results.txt').read_text().splitlines()[-1])
