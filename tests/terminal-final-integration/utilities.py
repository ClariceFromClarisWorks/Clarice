"""Run the real Core loader over all 50 accepted 1979 tools on a private guest."""
from pathlib import Path
import json,os,runpy,subprocess,sys,time,re
root=Path.cwd();label='integrated-utilities-checked';out=root/'outputs/terminal-final-integration';ev=out/'evidence'/label;ev.mkdir(parents=True,exist_ok=True)
pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment']
for k in ('P2_ROM','P2_SNOW_CONTROLS'):os.environ[k]=pins[k]['path']
os.environ['P2_BOOT_IMAGE']=pins['event_seed']['path']
subprocess.run(['python3','tests/terminal-phase2/media.py','prepare-events',label,'integrated-normal'],check=True)
d=root/'work/terminal-phase2'/label
pub=root.parent/'Clarice-Main-SelfUpdate-Merge/work/vi-standard-1979/repository'
rows=json.loads((out/'verification.json').read_text())['utilities'];stage=d/'tools';stage.mkdir()
for r in rows:(stage/r['name']).write_bytes((pub/r['payload']).read_bytes())
script='echo BEGIN\n'
for r in rows:script+='appinstall check /tmp/integration-tools/'+r['name']+'\necho '+r['name']+':$?\n'
script+='echo integrated | cat | tr a-z A-Z\nstatus runtime\necho DONE\n'
(d/'script').write_text(script);(d/'profile').write_text('sh /tmp/integration-check >/tmp/integration-results\n')
media=runpy.run_path('tests/terminal-phase2/media.py');hfs=media['hfs'];local='/src/work/terminal-phase2/'+label
hfs(d/'system.hda',['hmkdir ":System Folder:Clarice Data:tmp:integration-tools"',*[f'hcopy -r {local}/tools/{r["name"]} ":System Folder:Clarice Data:tmp:integration-tools:{r["name"]}"' for r in rows],f'hcopy -r {local}/script ":System Folder:Clarice Data:tmp:integration-check"',f'hcopy -r {local}/profile ":System Folder:Clarice Data:etc:profile"'])
sys.argv=['events.py',label];controls=runpy.run_path('tests/terminal-phase2/events.py');send=controls['send'];shot=controls['shot'];chord=controls['chord'];g=controls['g']
try:
 time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast')
 deadline=time.monotonic()+180
 while time.monotonic()<deadline:
  if b'INTEGRATED\nRuntime:' in (d/'system.hda').read_bytes() and re.search(rb'remaining=0\n[^\x00]{0,500}DONE\n',(d/'system.hda').read_bytes()):break
  if g.poll() is not None:raise RuntimeError('guest exited early')
  time.sleep(1)
 else:raise RuntimeError('utility guest completion timeout')
 send('speed video');shot('completed');chord(55,12);time.sleep(2)
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
hfs(d/'system.hda',['hcopy -r ":System Folder:Clarice Data:tmp:integration-results" /src/outputs/terminal-final-integration/evidence/'+label+'/results.txt'])
s=(ev/'results.txt').read_text();assert s.startswith('BEGIN\n') and s.endswith('DONE\n')
for r in rows:assert r['name']+':0\n' in s,r['name']
assert 'INTEGRATED\n' in s and 'remaining=0' in s
print('PASS all 50 accepted standard utilities through actual guest loader, pipeline execution, zero retained invocation memory')
