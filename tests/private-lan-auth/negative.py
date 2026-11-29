"""Private endpoint rejection, cooldown and recovery checks; no secrets recorded."""
import argparse,sys,time,json,telnetlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'remote-sessions'))
from client import Client
p=argparse.ArgumentParser();p.add_argument('--host',required=True);p.add_argument('--port',type=int,required=True);p.add_argument('--password-file',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();pw=a.password_file.read_text().strip();rows=[]
def connect():
 t=telnetlib.Telnet(a.host,a.port,10);t.set_option_negotiation_callback(lambda s,c,o:Client.option(None,s,c,o));return t
for name,supplied in [('wrong',b'invalid-fixture-value'),('empty',b''),('overlong',b'x'*140)]:
 t=connect();assert t.read_until(b'Password: ',20).endswith(b'Password: ');t.write(supplied+b'\r\necho AUTH_BYPASS\r\n');answer=t.read_until(b'Authentication failed.',30)
 assert b'Authentication failed.' in answer and b'AUTH_BYPASS' not in answer and b' > ' not in answer
 assert not supplied or supplied not in answer
 t.close();start=time.monotonic();u=None
 try:
  u=connect()
  try:denied=u.read_until(b'Password: ',2)
  except EOFError:denied=b''
  assert b'Password: ' not in denied and b' > ' not in denied
 except (ConnectionRefusedError,ConnectionResetError):pass
 finally:
  if u:u.close()
 rows.append(dict(test=name,rejected=True,immediate_retry_denied=True,retry_observation_s=time.monotonic()-start));a.output.write_text(json.dumps(rows,indent=2)+'\n');time.sleep(6)
# Pre-authentication cancellation must not admit a shell.
t=connect();assert t.read_until(b'Password: ',20).endswith(b'Password: ');t.write(pw[:4].encode()+b'\x03')
closed=False
try:answer=t.read_until(b'\0',20)
except EOFError:answer=b''
except ConnectionResetError:answer=b'';closed=True
assert (t.eof or closed) and b' > ' not in answer and pw[:4].encode() not in answer;t.close();time.sleep(2)
c=Client.__new__(Client);c.seq=0;c.t=connect();assert c.t.read_until(b'Password: ',20).endswith(b'Password: ');c.t.write(pw.encode()+b'\r\n');answer=c.t.read_until(b' > ',60);assert answer.endswith(b' > ') and pw.encode() not in answer
try:
 rc,out=c.command('echo recovered; free -b; status runtime',60);assert rc==0 and 'remaining=0' in out
 rows.append(dict(test='cancel-recovery',status=rc,output=out));c.t.write(b'exit\r\n');c.t.read_until(b'\0',20);assert c.t.eof
finally:c.close()
a.output.write_text(json.dumps(rows,indent=2)+'\n');print('PASS rejection, immediate retry denial, pre-auth cancellation and protected recovery')
