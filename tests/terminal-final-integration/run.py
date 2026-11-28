"""Fresh integration acceptance on private Snow disks using accepted fixtures."""
from pathlib import Path
import json,os,subprocess,shutil,runpy
root=Path.cwd();out=root/'outputs/terminal-final-integration';pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment']
env=os.environ.copy()
for k in ('P2_BOOT_IMAGE','P2_ROM','P2_SNOW','P2_SNOW_CONTROLS'):env[k]=pins[k]['path']
env['P2_EVIDENCE_ROOT']='outputs/terminal-final-integration/evidence'
for mode,label,build in [('bench','integrated-bench','integrated-bench'),('events','integrated-events','integrated-events'),('normal','integrated-normal-multi','integrated-normal'),('normal','integrated-normal-single','integrated-normal')]:
 if mode!='bench':env['P2_BOOT_IMAGE']=pins['event_seed']['path']
 print('Starting',label,flush=True)
 with (out/('run-'+label+'.txt')).open('w') as log:
  subprocess.run(['python3','tests/terminal-phase2/media.py','prepare' if mode=='bench' else 'prepare-events',label,build],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
  subprocess.run(['python3','tests/terminal-phase2/'+mode+'.py',label],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
 if mode!='bench':shutil.copytree(root/'outputs/terminal-phase2/evidence'/label,out/'evidence'/label)
 if mode=='events':
  runpy.run_path('tests/terminal-phase2/media.py')['hfs'](root/'work/terminal-phase2'/label/'system.hda',[
   'hcopy -r ":System Folder:Clarice Data:etc:clarice:clarice.conf" /src/outputs/terminal-final-integration/evidence/'+label+'/clarice.conf'])
 print('Completed',label,flush=True)
