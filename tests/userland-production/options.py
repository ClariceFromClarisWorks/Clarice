"""Option-order, malformed-option, and shell-owned argv regressions."""
from pathlib import Path
import os, subprocess, json
root=Path(__file__).resolve().parents[2]
exe=root/'work/netbsd-sort-host/sort'
env={**os.environ,'LC_ALL':'C','CLARICE_TEST_STATS':'1','CLARICE_TEST_ARGV':'1'}
rows=[]
data=b'b 2\na 10\nC 1\na 2\nb 2\n'
cases=[['-c'],['-s'],['-k','2,2'],['-t',' ','-k','2,2n'],['-b'],['-d'],['-f'],['-i'],['-n'],['-g'],['-h'],['-r'],['-u'],['-z'],['-k1,1r','-r'],['-r','-k1,1r'],['-k1,1','-f'],['-f','-k1,1'],['-k2,2','-n'],['-n','-k2,2'],['-k2,2n','-f'],['-f','-k2,2n']]
for args in cases:
 d=data.replace(b'\n',b'\0') if '-z' in args else data
 a=subprocess.run([str(exe),*args],input=d,capture_output=True,env=env)
 ref=subprocess.run(['/usr/bin/sort',*args],input=d,capture_output=True,env=env)
 rows.append(dict(args=args,passed=a.returncode==ref.returncode and a.stdout==ref.stdout and b'remaining=0' in a.stderr,status=a.returncode,output=a.stdout.decode(),reference=ref.stdout.decode()))
for args in [['-k'],['-t'],['-t','xx'],['-t',''],['-k','0'],['-k','x'],['-Q'],['--nonexistent'],['-o','output']]:
 a=subprocess.run([str(exe),*args],input=data,capture_output=True,env=env)
 rows.append(dict(args=args,passed=a.returncode!=0 and not a.stdout and b'remaining=0' in a.stderr,status=a.returncode))
(root/'work/userland-acceptance/evidence/options.json').write_text(json.dumps(rows,indent=2))
print(len(rows),sum(r['passed'] for r in rows));print([r for r in rows if not r['passed']])
assert all(r['passed'] for r in rows)
