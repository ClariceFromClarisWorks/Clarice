"""Run existing Snow fixtures with the accepted pins and private disk clones."""
from pathlib import Path
import json,os,runpy,shutil,subprocess,sys
mode,label,build=sys.argv[1:]
assert mode in ('bench','profile','events','normal')
root=Path.cwd();pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment']
env=os.environ.copy()
for key in ('P2_BOOT_IMAGE','P2_ROM','P2_SNOW','P2_SNOW_CONTROLS'):env[key]=pins[key]['path']
env['P2_EVIDENCE_ROOT']='outputs/terminal-resize/evidence'
if mode=='profile':env['P2_RESULTS_ONLY']='1'
else:env.pop('P2_RESULTS_ONLY',None)
if mode in ('events','normal'):env['P2_BOOT_IMAGE']=pins['event_seed']['path']
def run(*args):subprocess.run(['python3',*args],env=env,check=True)
run('tests/terminal-phase2/media.py','prepare-events' if mode in ('events','normal') else 'prepare',label,build)
run('tests/terminal-phase2/'+({'events':'events','normal':'normal'}.get(mode,'bench'))+'.py',label)
if mode in ('events','normal'):
 shutil.copytree(root/'outputs/terminal-phase2/evidence'/label,root/'outputs/terminal-resize/evidence'/label)
if mode=='events':
 media=runpy.run_path('tests/terminal-phase2/media.py')
 media['hfs'](root/'work/terminal-phase2'/label/'system.hda',[
  'hcopy -r ":System Folder:Clarice Data:etc:clarice:clarice.conf" /src/outputs/terminal-resize/evidence/'+label+'/clarice.conf'])
