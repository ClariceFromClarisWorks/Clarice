from pathlib import Path as P
import os,re,tempfile,subprocess as sp
exe=P('work/sh-host').resolve()
def run(src,d,fault=0):
 env=dict(os.environ,CLARICE_SHELL_ALLOC_STATS='1',CLARICE_SHELL_FAIL_ALLOC=str(fault))
 r=sp.run([exe,src],cwd=d,capture_output=True,env=env)
 assert b'remaining=0' in r.stderr and b'Sanitizer' not in r.stderr and b'leaked native' not in r.stderr and not list(P(d).glob('*clarice-pipe*')),(fault,r.stderr)
 return r
with tempfile.TemporaryDirectory() as d:
 cases=[('true'+' && true'*64,0,b''),('true'+' && true'*65,2,b''),('false && echo BAD || echo good; true || echo BAD && echo ok',0,b'good\nok\n'),('! false; echo $?; ! true; echo $?',0,b'0\n1\n')]
 for src,status,out in cases:
  r=run(src,d);assert r.returncode==status and r.stdout==out,(r.returncode,r.stdout,r.stderr)
 src='cat <<B\nsecond\nB\n';r=run(src,d);assert r.returncode==0 and r.stdout==b'second\n',(r.stdout,r.stderr)
 count=int(re.search(rb'calls=(\d+)',r.stderr)[1])
 for i in range(1,count+1):
  r=run(src,d,i);assert r.returncode in (0,1,2) and b'fault=1' in r.stderr,(i,r.stderr)
 print('64/65 AND-OR boundary, mixed short circuit, inverted pipeline and here-document passed;',count,'allocation positions exercised, no retained allocations or references')
