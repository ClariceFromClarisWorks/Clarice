from pathlib import Path
import json,os,runpy,subprocess,sys,time
root=Path.cwd();label=sys.argv[1];build=sys.argv[2];out=root/'outputs/command-startup-deep';pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment']
for k in ('P2_ROM','P2_SNOW_CONTROLS'):os.environ[k]=pins[k]['path']
os.environ['P2_BOOT_IMAGE']=pins['event_seed']['path']
subprocess.run(['python3','tests/terminal-phase2/media.py','prepare-events',label,build],check=True)
d=root/'work/terminal-phase2'/label
normal=len(sys.argv)>3 and sys.argv[3]=='normal'
retained=bool(os.environ.get('CP_RETAINED'))
(d/'profile').write_text('sh /tmp/startup-script 2>/tmp/startup-results\n' if normal else ('export STARTUP_RUNTIME_ONLY=1\n' if os.environ.get('CP_MARKED') else 'export STARTUP_SCOPED_ONLY=1\n' if os.environ.get('CP_SCOPED') else '')+'selftest startup >/tmp/startup-results\n')
if retained:(d/'profile').write_text('export STARTUP_SCOPED_ONLY=1\nsh /tmp/startup-script\n')
if os.environ.get('CP_TIME'):(d/'profile').write_text('export STARTUP_TIME_PROFILE=1\nsh /tmp/startup-script 2>/tmp/startup-results\n')
media=runpy.run_path('tests/terminal-phase2/media.py');hfs=media['hfs'];local='/src/work/terminal-phase2/'+label
hfs(d/'system.hda',[f'hcopy -r {local}/profile ":System Folder:Clarice Data:etc:profile"'])
rows=json.loads((root/'outputs/terminal-final-integration/verification.json').read_text())['utilities']
pub=root.parent/'Clarice-Main-SelfUpdate-Merge/work/vi-standard-1979/repository'
cmd=[]
for row in rows:
 if row['name'] in ('basename','ls','cat','awk'):
  (d/row['name']).write_bytes((root/'work/startup-runtime'/(row['name']+'.clx') if os.environ.get('CP_MARKED') and row['name'] in ('basename','awk') else pub/row['payload']).read_bytes())
  cmd.append(f'hcopy -r {local}/{row["name"]} ":System Folder:Clarice Data:bin:{row["name"]}"')
if normal or retained:
 script='history off\n'
 for case in [':','pwd','basename /tmp/example','ls /tmp/p2-text','cat /tmp/p2-text','awk \"BEGIN {print 1}\"','basename /tmp/example | cat']:
  script+='echo CASE '+case+' >&2\n'
  script+='time '+case+'\nstatus runtime >&2\n'
  for run in range(3):script+="time sh -c 'for i in 1 2 3 4 5 6 7 8 9 10; do "+case+"; done'\nstatus runtime >&2\n"
 script+="basename /tmp/example >/tmp/base-output; echo base=$? >&2\ncat /tmp/p2-text | cat >/tmp/cat-output; echo pipe=$? >&2\ncat /missing; echo missing=$? >&2\ncat --bad; echo invalid=$? >&2\necho recovered\necho STARTUP DONE >&2\n"
 if retained:script='if false; then\n'+script+'fi\nselftest startup >/tmp/startup-results\n'
 (d/'script').write_text(script)
 cmd.append(f'hcopy -r {local}/script ":System Folder:Clarice Data:tmp:startup-script"')
hfs(d/'system.hda',cmd)
sys.argv=['events.py',label];controls=runpy.run_path('tests/terminal-phase2/events.py');send=controls['send'];chord=controls['chord'];g=controls['g']
try:
 time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31)
 deadline=time.monotonic()+600
 while time.monotonic()<deadline:
  if b'\nSTARTUP DONE\n' in (d/'system.hda').read_bytes():break
  if g.poll() is not None:raise RuntimeError('guest exited')
  time.sleep(1)
 else:raise RuntimeError('timeout')
 controls['shot']('complete')
 if normal:
  codes={'w':13,'h':4,'i':34,'l':37,'e':14,'t':17,'r':15,'u':32,'d':2,'o':31,'n':45,'c':8,'a':0,'v':9,'s':1,'m':46,'p':35,'b':11,'f':3,'x':7,' ':49,';':41,'/':44,'-':27,'\n':36}
  def typing(s):send('key '+' '.join(str(codes[c]) for c in s))
  typing('while true; do true; done\n');time.sleep(.5);chord(55,47);time.sleep(.5)
  typing('echo ');send('down 56');send('key 21 44');send('up 56');typing(' ');send('down 56');send('key 47');send('up 56');typing('/tmp/startup-cancel\n')
  typing('echo alive\n');time.sleep(.6)
 chord(55,12);time.sleep(2)
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
hfs(d/'system.hda',[f'hcopy -r ":System Folder:Clarice Data:tmp:startup-results" /src/outputs/command-startup-deep/{label}.csv'])
if normal:
 hfs(d/'system.hda',[f'hcopy -r ":System Folder:Clarice Data:tmp:{n}-output" /src/outputs/command-startup-deep/{label}-{n}.txt' for n in ('base','cat')])
 hfs(d/'system.hda',[f'hcopy -r ":System Folder:Clarice Data:tmp:startup-cancel" /src/outputs/command-startup-deep/{label}-cancel.txt'])
 assert (out/(label+'-cancel.txt')).read_bytes().strip()==b'130'
 assert (out/(label+'-base.txt')).read_bytes()==b'example\n'
 assert (out/(label+'-cat.txt')).read_bytes()==b'phase-two-output\n'
print((out/(label+'.csv')).read_text())
