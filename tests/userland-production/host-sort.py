from pathlib import Path
import tempfile,subprocess,os,json,random
root=Path(__file__).resolve().parents[2];r=root/"work/userland-acceptance";rows=[]
with tempfile.TemporaryDirectory(prefix='sq-',dir='/tmp') as td:
 p=Path(td);random.seed(1979)
 for size in [1024,4096,8192,16384,32768,65536]:
  data=b''.join(f'{random.randrange(2000):07}\n'.encode() for _ in range(size//8));(p/f'f{size}').write_bytes(data)
 (p/'empty').write_bytes(b'');(p/'long').write_bytes(b'z'*32768+b'\n'+b'a'*16384+b'\n');(p/'mixed').write_bytes(b'Z 2\na 10\nB 2\na 10\n');(p/'asc').write_bytes(b'a\nb\nc\n')
 for tool in ['nesmall']:
  exe=str(root/'work/netbsd-sort-host/sort')
  cases=[]
  for size in [1024,4096,8192,16384,32768,65536]:
   for mode,args in [('plain',[]),('numeric',['-n']),('reverse',['-r']),('unique',['-u'])]:cases.append((mode+str(size),args+[f'f{size}'],{},None))
  cases += [('multi',['f1024','f4096'],{},None),('empty',['empty'],{},None),('long',['long'],{},None),('fold',['-f','mixed'],{},None),('key',['-k','2,2n','mixed'],{},None),('check',['-c','asc'],{},None),('merge',['-m','asc','asc'],{},None),('output-option',['-o','protected','mixed'],{},2),('missing',['absent'],{},2)]
  for label,env in [('oom',{'CLARICE_TEST_ALLOC_BUDGET':'0'}),('pressure',{'CLARICE_TEST_ALLOC_BUDGET':'262144'}),('readfail',{'CLARICE_FAIL_READ':'1'}),('writefail',{'CLARICE_FAIL_WRITE':'1'}),('cancel',{'CLARICE_CANCEL_AFTER':'30'}),('spoolfail',{'CLARICE_FAIL_FILE_WRITE':'1'})]:cases.append((label,(['-Dm'] if label=='spoolfail' else [])+['f65536'],env,130 if label=='cancel' else -1))
  for label,args,env,want in cases:
   (p/'protected').write_bytes(b'unchanged')
   a=subprocess.run([exe,*args],cwd=p,capture_output=True,env={**os.environ,'LC_ALL':'C','CLARICE_TEST_STATS':'1','CLARICE_TEST_ARGV':'1','CLARICE_TEST_TMP':td,**env},timeout=90)
   if want is None:
    ref=subprocess.run(['/usr/bin/sort',*args],cwd=p,capture_output=True,env={**os.environ,'LC_ALL':'C'});ok=a.returncode==ref.returncode and a.stdout==ref.stdout
   elif label=='pressure' and tool=='nesmall':
    ref=subprocess.run(['/usr/bin/sort','f65536'],cwd=p,capture_output=True,env={**os.environ,'LC_ALL':'C'});ok=(a.returncode==0 and a.stdout==ref.stdout) or a.returncode!=0
   else:ok=(a.returncode!=0 if want==-1 else a.returncode==want)
   err=a.stderr.decode(errors='replace');ok &= 'remaining=0' in err and 'Sanitizer' not in err and 'runtime error:' not in err and (p/'protected').read_bytes()==b'unchanged' and not list(p.glob('clarice-*'))
   rows.append(dict(tool=tool,case=label,status=a.returncode,passed=ok,stderr=err,bytes=len(a.stdout)))
(r/'evidence/sort-host.json').write_text(json.dumps(rows,indent=2));print(len(rows),sum(v['passed'] for v in rows));print([v for v in rows if not v['passed']])

assert all(v["passed"] for v in rows), "candidate regression failed"
