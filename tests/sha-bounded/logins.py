"""Matched full logins; private password stays out of arguments and reports."""
import argparse,json,sys,time,telnetlib,re
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'remote-sessions'))
from client import Client
p=argparse.ArgumentParser();p.add_argument('--host',required=True);p.add_argument('--port',type=int,required=True);p.add_argument('--password-file',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--profile',action='store_true');a=p.parse_args()
secret=a.password_file.read_text().strip().encode();rows=[]
for i in range(3):
 c=Client.__new__(Client);c.seq=0;t=time.monotonic();c.t=telnetlib.Telnet(a.host,a.port,10);c.t.set_option_negotiation_callback(c.option)
 try:
  assert c.t.read_until(b'Password: ',30).endswith(b'Password: ')
  password_at=time.monotonic();c.t.write(secret+b'\r\n');answer=c.t.read_until(b' > ',120);ready=time.monotonic()
  assert answer.endswith(b' > ') and secret not in answer
  rc,out=c.command('free -b; status runtime',60);assert rc==0 and 'remaining=0' in out
  c.t.write(b'exit\r\n');c.t.read_until(b'\0',20);assert c.t.eof
  row=dict(sample=i,connect_to_prompt_s=ready-t,password_to_prompt_s=ready-password_at,status=rc,output=out,logout_eof=True)
  if a.profile:
   fields='accepted password_queued last_option first_input line_received derive_start derive_end session_ready prompt_queued prompt_submitted send_completed derive_yield_count derive_yield_ticks'.split()
   m=re.search(r'PROFILE ([0-9 ]+)\r',out);assert m is not None
   values=list(map(int,m[1].split()));assert len(values)==len(fields)
   row['guest']=dict(zip(fields,values))
  rows.append(row);a.output.write_text(json.dumps(rows,indent=2)+'\n');print(i,round(ready-t,3),round(ready-password_at,3),flush=True)
 finally:c.close()
 time.sleep(2)
