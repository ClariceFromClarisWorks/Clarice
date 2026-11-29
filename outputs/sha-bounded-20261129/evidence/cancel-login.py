import sys,telnetlib,time,subprocess,json
from pathlib import Path
sys.path.insert(0,'tests/remote-sessions')
from client import Client
pw=Path('work/guest/secret').read_text().strip()
t=telnetlib.Telnet('127.0.0.1',23792,8);t.set_option_negotiation_callback(lambda s,c,o:Client.option(None,s,c,o))
assert t.read_until(b'Password: ',20).endswith(b'Password: ')
t.write(pw[:4].encode()+b'\x03')
try:answer=t.read_until(b'\0',30)
except EOFError:answer=b''
assert t.eof and b' > ' not in answer and pw[:4].encode() not in answer
t.close();time.sleep(6)
c=Client(23792,pw)
try:
 rc,out=c.command('netheap2; status runtime');assert rc==0 and 'remaining=0' in out
 Path('work/sha-bounded/snow-cancel.json').write_text(json.dumps(dict(cancelled=True,no_shell=True,status=rc,recovery=out),indent=2)+'\n')
 print('PASS authentication cancellation and protected reconnect')
finally:c.close()
