"""Sequential focused acceptance; individual scripts retain guest evidence."""
from pathlib import Path
import subprocess,time,json,sys
out=Path('outputs/hfs-reconciliation-1985');rows=[]
jobs=[['tests/hfs-reconciliation-1985/catalog.py','diag','hfs-1985-after-diag','hfs-reconciliation-1985/candidate-diag','build'],['tests/hfs-reconciliation-1985/catalog.py','normal','hfs-1985-before-normal3','hfs-reconciliation-1985/baseline','hfs-reconciliation-1985/baseline'],['tests/hfs-reconciliation-1985/catalog.py','normal','hfs-1985-after-normal2','build','build'],['tests/hfs-reconciliation-1985/combined-utilities.py'],['tests/font-preferences/snow.py','hfs-1985-font-diag','diag','hfs-reconciliation-1985/font-diag'],['tests/font-preferences/snow.py','hfs-1985-font-valid','valid','build'],['tests/font-preferences/restart.py','hfs-1985-font-valid'],['tests/native-mono/ordinary.py','hfs-1985','build'],['tests/performance-rollup-1984/normal-limits.py','hfs-1985-limits','build'],['tests/performance-rollup-1984/normal-limits.py','hfs-1985-single-limits','build'],['tests/performance-rollup-1984/sed-core.py','hfs-1985-sed','build'],['tests/performance-rollup-1984/keys.py','hfs-1985-keys','build']]
for i,args in list(enumerate(jobs))[int(sys.argv[1]) if len(sys.argv)>1 else 0:]:
 name='snow-'+str(i)+'-'+Path(args[0]).stem;start=time.monotonic()
 with (out/(name+'.txt')).open('w') as f:p=subprocess.run([sys.executable,*args],stdout=f,stderr=subprocess.STDOUT)
 rows.append(dict(args=args,status=p.returncode,host_elapsed_s=time.monotonic()-start,log=name+'.txt'));(out/'snow-jobs.json').write_text(json.dumps(rows,indent=2)+'\n')
 print(name,p.returncode,flush=True)
 if p.returncode:raise SystemExit(p.returncode)
