"""Focused explicit physical endpoint checks; private verifier is configured separately."""
import argparse,sys,json,time,socket,telnetlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'se-performance'));from client import Client
p=argparse.ArgumentParser();p.add_argument('--password-file',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();pw=a.password_file.read_text().strip();rows=[]
def save(name,**kw):
 assert pw not in repr(kw)
 rows.append(dict(test=name,**kw));a.output.write_text(json.dumps(rows,indent=2)+'\n');print(name,flush=True)
c=Client(password=pw)
try:
 for i in range(3):
  rc,out=c.command('/tmp/telnet-life/heap; status runtime',60);assert rc==0 and 'remaining=0' in out;save('warm-heap-'+str(i),output=out)
 try:
  s=socket.create_connection(('192.168.1.252',2323),8);s.settimeout(4)
  try:
   try:r=s.recv(1024)
   except (ConnectionResetError,socket.timeout):r=b''
   assert b'Password:' not in r and b' > ' not in r
   save('second-client-no-shell',response=repr(r))
  finally:s.close()
 except (ConnectionRefusedError,ConnectionResetError):save('second-client-refused')
 rc,out=c.command('cat /tmp/accept1985/text',90);assert rc==0 and out.splitlines().count('alpha beta gamma')==512;save('complete-output',rows=512)
 for name,source,key in [('ETX','sh /tmp/accept1985/shell-loop',b'\x03'),('IAC-IP','sort -n /tmp/accept1985/sort64',telnetlib.IAC+telnetlib.IP)]:
  c.t.write((source+'\r\n').encode());time.sleep(3);c.t.sock.sendall(key);answer=c.t.read_until(b' > ',90).decode('latin1');assert answer.endswith(' > ')
  rc,out=c.command("printf 'CANCEL:%d\\n' $?; status runtime; /tmp/telnet-life/heap",60);assert rc==0 and 'CANCEL:130\r\n' in out and 'remaining=0' in out;save(name,output=out)
 rc,out=c.command('echo recovered; /tmp/telnet-life/heap; remote status; status runtime',60);assert rc==0 and 'Serial service disabled' in out and 'remaining=0' in out;save('recovered',output=out)
 c.t.write(b'exit\r\n');c.t.read_until(b'\0',20);assert c.t.eof
finally:c.close()
print('PASS physical data/cancel/ownership checks',flush=True)
