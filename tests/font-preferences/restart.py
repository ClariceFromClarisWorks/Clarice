"""Restart only an already stopped private font UI fixture; never mounts live media."""
from pathlib import Path
import runpy,os,sys,json,time
root=Path.cwd();pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment'];os.environ['P2_SNOW_CONTROLS']=pins['P2_SNOW_CONTROLS']['path']
ctl=runpy.run_path('tests/terminal-phase2/events.py');send,shot,chord,g=[ctl[x] for x in ['send','shot','chord','g']]
try:
 time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast');time.sleep(4);shot('restart-prompt')
 send('speed video');chord(55,43);time.sleep(1.5);shot('restart-preferences')
 send('click 280 285 1');time.sleep(.5);chord(55,12);time.sleep(1.5);shot('restart-quit')
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
