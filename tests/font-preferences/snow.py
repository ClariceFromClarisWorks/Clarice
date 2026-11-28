"""Private System 6 fixture; real native Preferences plus opt-in regression run."""
from pathlib import Path
import os,sys,json,subprocess,runpy,time,re
root=Path.cwd();pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment'];os.environ['PATH']='/opt/local/bin:'+os.environ['PATH']
os.environ['P2_BOOT_IMAGE']=pins['event_seed']['path'];os.environ['P2_SNOW_CONTROLS']=pins['P2_SNOW_CONTROLS']['path']
label=sys.argv[1];mode=sys.argv[2];build=sys.argv[3];d=root/'work/terminal-phase2'/label
subprocess.run([sys.executable,'tests/terminal-phase2/media.py','prepare-events',label,build],check=True)
hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs']
profile=d/'profile';profile.write_text(('' if mode in ('migration','proportional','missing','valid') else 'prefs size '+('9' if mode=='diag' else '11')+'\n')+'prefs >/tmp/font-before\nstatus runtime >/tmp/font-memory-before\n')
hfs(d/'system.hda',['hcopy -r /src/'+str(profile.relative_to(root))+' ":System Folder:Clarice Data:etc:profile"'])
if mode in ('migration','proportional','missing','valid'):
 config=d/'legacy-font.conf';config.write_text('font='+{'migration':'Monaco','proportional':'Geneva','missing':'Absent Font','valid':'Monaco'}[mode]+'\nsize='+('11' if mode=='migration' else '12')+'\nwidth=416\nheight=264\nfill=0\n')
 hfs(d/'system.hda',['hcopy -r /src/'+str(config.relative_to(root))+' ":System Folder:Clarice Data:etc:clarice:clarice.conf"'])
sys.argv=[sys.argv[0],label];ctl=runpy.run_path('tests/terminal-phase2/events.py');send,shot,chord,g=[ctl[x] for x in ['send','shot','chord','g']]
codes={'a':0,'s':1,'d':2,'f':3,'h':4,'g':5,'z':6,'x':7,'c':8,'v':9,'b':11,'q':12,'w':13,'e':14,'r':15,'y':16,'t':17,'1':18,'2':19,'3':20,'4':21,'6':22,'5':23,'9':25,'7':26,'-':27,'8':28,'0':29,'o':31,'u':32,'i':34,'p':35,'l':37,'j':38,'k':40,';':41,',':43,'/':44,'n':45,'m':46,'.':47,' ':49,'\n':36}
def type_text(text):
 for c in text:
  if c in '$?>':send('down 56');send('key '+str({'$':21,'?':44,'>':47}[c]));send('up 56')
  else:send('key '+str(codes[c]))
def click(x,y):send(f'click {x} {y} 1');time.sleep(.25)
try:
 time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);click(237,198);chord(55,31);send('speed fast');time.sleep(5);shot('launch')
 if mode in ('diag','baseline'):
  for i in range(300):
   raw=(d/'system.hda').read_bytes()
   if re.search(rb'FONT-END failures=\d+ heap=\d+\n' if mode=='diag' else rb'FBASE11-END failures=\d+ heap=\d+\n',raw):break
   if g.poll() is not None:raise RuntimeError('guest stopped')
   time.sleep(.5)
  else:raise RuntimeError('diagnostics timeout')
  time.sleep(1);shot('diag-complete')
 else:
  send('speed video');chord(55,43);time.sleep(.5);shot('preferences-scaled')
  # Leave the actual popup open for the host inspection command loop.
  print('READY normal UI',flush=True)
  if mode in ('migration','proportional','missing','valid'):
   click(375,285);time.sleep(.5);type_text('prefs >/tmp/font-after\nstatus runtime >/tmp/font-memory-after\n');time.sleep(1)
  for line in ([] if mode in ('migration','proportional','missing','valid') else sys.stdin):
   line=line.strip()
   if line=='done':break
   if line.startswith('shot '):shot(line[5:])
   elif line.startswith('type '):type_text(line[5:].replace('\\n','\n'))
   else:send(line)
   print('OK',flush=True)
 send('speed video');chord(55,12);time.sleep(1.5);shot('quit')
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
names=['font-before','font-memory-before']+(['usability.txt'] if mode in ('diag','baseline') else ['font-after','font-memory-after'])
for name in names:
 hfs(d/'system.hda',['hcopy -r ":System Folder:Clarice Data:tmp:'+name+'" /src/'+str(d.relative_to(root))+'/'+name])
if mode in ('migration','proportional','missing','valid'):
 hfs(d/'system.hda',['hcopy -r ":System Folder:Clarice Data:etc:clarice:clarice.conf" /src/'+str(d.relative_to(root))+'/saved.conf'])
if mode=='diag':
 text=(d/'usability.txt').read_text();print(text);assert not re.search(r'^FAIL ',text,re.M)
