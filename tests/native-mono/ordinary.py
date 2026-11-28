"""Matched ordinary 68000 scroll regression on private stopped-media clones."""
from pathlib import Path
import os,sys,json,runpy,subprocess,time,re
root=Path.cwd();label,build=sys.argv[1:];pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment']
os.environ['P2_BOOT_IMAGE']=pins['event_seed']['path'];os.environ['P2_SNOW_CONTROLS']=pins['P2_SNOW_CONTROLS']['path']
subprocess.run([sys.executable,'tests/terminal-phase2/media.py','prepare-events',label,build],check=True)
d=root/'work/terminal-phase2'/label;hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs']
(d/'profile').write_text('prefs size 9\nprefs columns 80\n{ time scrollbench native; time scrollbench native; time scrollbench native; } 2>/tmp/mono-timing\nstatus runtime >/tmp/mono-memory\necho MONO-BENCH-DONE >/tmp/mono-done\n')
hfs(d/'system.hda',[f'hcopy -r /src/work/terminal-phase2/{label}/profile ":System Folder:Clarice Data:etc:profile"'])
sys.argv=['events.py',label];c=runpy.run_path('tests/terminal-phase2/events.py');send,chord,g=[c[k] for k in ('send','chord','g')]
try:
 time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast')
 for i in range(300):
  if b'MONO-BENCH-DONE\n' in (d/'system.hda').read_bytes():break
  if g.poll() is not None:raise RuntimeError('guest stopped')
  time.sleep(.5)
 else:raise RuntimeError('timeout')
 send('speed video');chord(55,12);time.sleep(1)
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
for name in ('native-scroll-report.txt','mono-timing','mono-memory'):
 hfs(d/'system.hda',[f'hcopy -r ":System Folder:Clarice Data:tmp:{name}" /src/outputs/native-mono/{label}-{name}'])
text=(root/'outputs/native-mono'/f'{label}-native-scroll-report.txt').read_text();assert 'NATIVE_SCROLL_TEST PASS' in text;print(text)
