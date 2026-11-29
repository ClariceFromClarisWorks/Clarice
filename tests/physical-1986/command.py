"""Explicit physical SE only; read the existing private test credential."""
from pathlib import Path
import sys,json,time
r=Path.cwd();sys.path.insert(0,str(r/'tests/se-performance'));from client import Client
pw=(r/'work/physical-1986/password').read_text().strip();c=Client(password=pw);start=time.monotonic()
try:
 command=sys.argv[1];label=sys.argv[2];timeout=int(sys.argv[3]) if len(sys.argv)>3 else 120
 rc,out=c.command(command,timeout);assert pw not in out
 data={'command':command,'status':rc,'output':out,'host_elapsed_seconds':time.monotonic()-start,'timing_scope':'Endpoint time includes transport/authentication; not Macintosh rendering time'}
 (r/'outputs/physical-1986'/(label+'.json')).write_text(json.dumps(data,indent=2)+'\n');print('status',rc);print(out[-6000:])
finally:c.close()
