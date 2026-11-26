from pathlib import Path
import runpy,sys,time,re,subprocess,struct
root=Path.cwd();d=root/'work/terminal-phase2'/sys.argv[1]
image='ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c'
def hfs(cmd):
 subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(root)+':/src',image,'sh','-ec','hmount /src/work/terminal-phase2/'+d.name+'/system.hda\n'+cmd+'\nhumount'],check=True,stdout=subprocess.DEVNULL)
hfs('hcopy -r /src/work/terminal-phase2/normal-profile ":System Folder:Clarice Data:etc:profile"\nhcopy -r /src/work/terminal-phase2/normal-script ":System Folder:Clarice Data:tmp:p1-normal"')
if d.name.endswith('single'):
 disk=d/'system.hda';b=bytearray(disk.read_bytes());start=96*512+0x5a
 assert b[start:start+12]==b'\x0bMultiFinder'
 b[start:start+16]=struct.pack('16p',b'Finder');disk.write_bytes(b)
controls=runpy.run_path('tests/terminal-phase2/events.py')
send=controls['send'];shot=controls['shot'];chord=controls['chord'];g=controls['g']
codes={'a':0,'s':1,'d':2,'f':3,'h':4,'g':5,'z':6,'x':7,'c':8,'v':9,'b':11,'q':12,'w':13,'e':14,'r':15,'y':16,'t':17,'1':18,'2':19,'3':20,'4':21,'5':23,'-':27,'o':31,'u':32,'i':34,'p':35,'l':37,'j':38,'k':40,';':41,'/':44,'n':45,'m':46,'.':47,' ':49, '\n':36}
def type_text(s):
 batch=[]
 def flush():
  if batch:send('key '+' '.join(batch));batch.clear()
 for c in s:
  if c in '$?>':flush();send('down 56');send('key '+str({'$':21,'?':44,'>':47}[c]));send('up 56')
  else:batch.append(str(codes[c]))
 flush()
try:
 time.sleep(3);shot('finder');send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast')
 time.sleep(5);shot('launched');send('speed video')
 type_text('echo '+'abcd'*25+'q');send('key 51');type_text(' >/tmp/p1-wrap\n')
 type_text('while :; do :; done\n'.replace(':','true'));time.sleep(.5);chord(55,47);time.sleep(.6)
 type_text('echo $? >/tmp/p1-cancel\n');type_text('echo recovered\n');time.sleep(.5);shot('prompt')
 if d.name.endswith('-multi'):
  send('move 489 9');time.sleep(.3);shot('before-switch')
  def content(name):
   pixels=(d/(name+'.ppm')).read_bytes().split(b'\n',3)[3]
   return b''.join(pixels[(y*512+3)*3:(y*512+419)*3] for y in range(41,305))
  for i in range(3):
   send('click 489 9 1');time.sleep(1.4);shot('away'+str(i))
   send('click 489 9 1');time.sleep(1.6);shot('back'+str(i))
   assert content('away'+str(i))!=content('before-switch')
   assert content('back'+str(i))==content('before-switch'),i
  type_text('echo alive\n');time.sleep(.4);shot('responsive')
 chord(55,12);time.sleep(2);shot('quit')
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
out='/src/work/terminal-phase2/'+d.name+'/'
hfs('\n'.join('hcopy -r ":System Folder:Clarice Data:tmp:'+name+'" '+out+name for name in ['p1-wrap','p1-cancel','p1-heap']))
assert (d/'p1-wrap').read_bytes()==(('abcd'*25)+'\n').encode()
assert (d/'p1-cancel').read_bytes().strip()==b'130'
print((d/'p1-heap').read_text(),flush=True)

out=root/'outputs/terminal-phase2/evidence'/d.name
out.mkdir(parents=True,exist_ok=True)
import shutil,hashlib,json
for name in ['p1-wrap','p1-cancel','p1-heap']:shutil.copyfile(d/name,out/name)
shots={p.stem:hashlib.sha256(p.read_bytes()).hexdigest() for p in d.glob('*.ppm')}
(out/'frames.json').write_text(json.dumps(shots,indent=2)+'\n')
print('PASS normal input, cancellation 130, next command, heap recovery and quit; '+d.name)
