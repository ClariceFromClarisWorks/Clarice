from pathlib import Path
import subprocess,os,tempfile,json
root=Path(__file__).resolve().parents[2];r=root/"work/userland-acceptance";rows=[]
with tempfile.TemporaryDirectory(prefix='sort-ext-',dir='/tmp') as td:
 p=Path(td)
 tests=[('ties',['-n'],b'2 z\n2 a\n1 q\n',b'1 q\n2 a\n2 z\n'),('stable',['-ns'],b'2 z\n2 a\n1 q\n',b'1 q\n2 z\n2 a\n'),('general',['-g'],b'1e3\n2\n-3e2\nNaN\nfoo\ninf\n-inf\n',b'foo\nNaN\n-inf\n-3e2\n2\n1e3\ninf\n'),('human',['-h'],b'2M\n1000K\n1M\n2\n',b'2\n1000K\n1M\n2M\n'),('nul',['-z'],b'z\0a\0b\0',b'a\0b\0z\0'),('key',['-k','2,2g'],b'a 1e3\nb 4\nc -2\n',b'c -2\nb 4\na 1e3\n')]
 for label,args,data,want in tests:
  for repeat in [1,800]:
   for reverse in [False,True]:
    opts=args+(['-r'] if reverse else []);a=subprocess.run([str(root/'work/netbsd-sort-host/sort'),*opts],input=data*repeat,capture_output=True,env={**os.environ,'CLARICE_TEST_STATS':'1','CLARICE_TEST_ARGV':'1'},timeout=60)
    sep=b'\0' if label=='nul' else b'\n';records=want.split(sep)[:-1]
    if label=='stable' and repeat>1:expected=records[:1]*repeat+records[1:]*repeat
    else:expected=[line for line in records for _ in range(repeat)]
    if reverse:expected=expected[::-1] if label!='stable' else records[1:]*repeat+records[:1]*repeat
    expected=sep.join(expected)+sep
    rows.append(dict(tool='sort',case=f'{label}-{repeat}-{reverse}',passed=a.returncode==0 and a.stdout==expected and b'remaining=0' in a.stderr,status=a.returncode,stderr=a.stderr.decode(errors='replace')))
(r/'evidence/sort-extended-host.json').write_text(json.dumps(rows,indent=2));print(len(rows),sum(v['passed'] for v in rows));print([v for v in rows if not v['passed']])

assert all(v["passed"] for v in rows), "candidate regression failed"
