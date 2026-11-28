from pathlib import Path
import os,subprocess,json
r=Path(__file__).resolve().parents[2];exe=r/'work/netbsd-sort-host/sort';rows=[]
for size in [1023,1024,8192,70000]:
 for flag in ['-c','-C']:
  for ordered in [True,False]:
   data=(b'a'*size+b'\n'+b'z'*size+b'\n') if ordered else (b'z'*size+b'\n'+b'a'*size+b'\n')
   for budget in [None,'0','1024','32768']:
    env={**os.environ,'CLARICE_TEST_STATS':'1','CLARICE_TEST_ARGV':'1'}
    if budget:env['CLARICE_TEST_ALLOC_BUDGET']=budget
    p=subprocess.run([str(exe),flag],input=data,capture_output=True,env=env)
    valid=(p.returncode==(0 if ordered else 1)) if budget is None else (p.returncode!=0 or ordered)
    valid &= b'remaining=0' in p.stderr and b'Sanitizer' not in p.stderr and b'runtime error:' not in p.stderr
    rows.append(dict(size=size,flag=flag,ordered=ordered,budget=budget,status=p.returncode,passed=valid))
(r/'work/userland-acceptance/evidence/check-records.json').write_text(json.dumps(rows,indent=2));print(len(rows),sum(v['passed'] for v in rows));assert all(v['passed'] for v in rows)
