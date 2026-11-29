"""Explicit endpoint lifecycle check; timings include host/network/authentication."""
import argparse,json,sys,time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'se-performance'))
from client import Client
p=argparse.ArgumentParser();p.add_argument('--host',required=True);p.add_argument('--port',type=int,default=2323);p.add_argument('--password-file',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cycles',type=int,default=10);p.add_argument('--require-no-retry',action='store_true');p.add_argument('--ending',choices=['logout','disconnect'],default='logout');a=p.parse_args()
secret=a.password_file.read_text().strip();rows=[]
for cycle in range(a.cycles):
 start=time.monotonic();deadline=start+10;errors=[];c=None
 while time.monotonic()<deadline:
  try:c=Client(host=a.host,port=a.port,password=secret);break
  except (ConnectionRefusedError,ConnectionResetError,EOFError) as e:
   errors.append(dict(elapsed_seconds=time.monotonic()-start,error=type(e).__name__));time.sleep(.05)
 if c is None:raise RuntimeError('listener unavailable after bounded retry')
 try:
  ready=time.monotonic()-start
  rc,text=c.command('echo LIFE-'+str(cycle)+'; status runtime',30)
  assert rc==0 and 'remaining=0' in text and secret not in text
  # A final command immediately followed by exit checks that logout drains its
  # final output before EOF; no idle sleep is inserted before the next login.
  if a.ending=='logout':
   c.t.write(b"printf 'LOGOUT-LAST\\n'; exit\r\n")
   answer=c.t.read_until(b'\0',20)
   assert c.t.eof and b'\r\nLOGOUT-LAST\r\n' in answer,repr(answer)
  else:c.close();answer=b''
  rows.append(dict(cycle=cycle,retries=errors,host_login_seconds=ready,output=text,logout_tail=answer.decode('latin1')))
  a.output.write_text(json.dumps(dict(ending=a.ending,timing_scope='host endpoint elapsed, including network/auth; not guest render time',rows=rows),indent=2)+'\n')
  if a.require_no_retry:assert not errors,errors
  print(cycle,'retries',len(errors),'host_login_seconds',round(ready,3),flush=True)
 finally:c.close()
print('PASS bounded reconnect and complete logout output where requested',flush=True)
