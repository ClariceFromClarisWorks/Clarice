"""Focused normal68000/System6 lifecycle checks on the private stopped clone.
Prepare media as described in README.md; never uses physical-Mac endpoints.
"""
from pathlib import Path
import os,sys,time,subprocess,json,runpy,argparse
parser=argparse.ArgumentParser();parser.add_argument('--label',default='final');args=parser.parse_args();assert args.label.isalnum();
root=Path.cwd();d=root/('work/telnet-lifecycle/snow-'+args.label);out=root/('outputs/telnet-lifecycle/snow-'+args.label);out.mkdir(exist_ok=True,parents=True)
exe=root.parent/'Clarice-Main-SelfUpdate-Merge/work/managed-1983/net'
rom='/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM'
secret=d/'secret';env={**os.environ,'SNOW_TELNET_FORWARD':'23896,10.0.0.2:2323'}
g=subprocess.Popen([str(exe),rom,str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'),env=env)
def send(s):
 g.stdin.write(s+'\n');g.stdin.flush();answer=g.stdout.readline().strip();assert answer=='ok' or s=='quit',(s,answer)
def chord(a,b):
 for s in ('down '+str(a),'down '+str(b),'up '+str(b),'up '+str(a)):send(s)
codes=dict(zip('abcdefghijklmnopqrstuvwxyz',[0,11,8,2,14,3,5,4,34,38,40,37,46,45,31,35,12,15,1,17,32,9,13,7,16,6]));codes.update(dict(zip('0123456789',[29,18,19,20,21,23,22,26,28,25])));codes.update({' ':49,'.':47,'/':44,';':41,'-':27,'\n':36})
def type_(s):
 send('speed video')
 for c in s:
  if c in '$?>':chord(56,{'$':21,'?':44,'>':47}[c])
  else:send('key '+str(codes[c]))
 send('speed fast')
def frame(n):send('frame '+str(out/('snow-'+n+'.ppm')))
sys.path.insert(0,str(root/'tests/se-performance'));from client import Client
rows=[];peer=None
try:
 time.sleep(4);send('speed video');send('click 365 107 1');chord(55,31);send('speed fast');time.sleep(4);frame('ready')
 for ending in ['logout','disconnect']:
  subprocess.run([sys.executable,'tests/telnet-lifecycle/reconnect.py','--host','127.0.0.1','--port','23896','--password-file',str(secret),'--output',str(out/('snow-reconnect-'+ending+'.json')),'--cycles','12','--ending',ending,'--require-no-retry'],check=True)
 time.sleep(.3)
 subprocess.run([sys.executable,'tests/private-lan-auth/negative.py','--host','127.0.0.1','--port','23896','--password-file',str(secret),'--output',str(out/'snow-negative.json')],check=True)
 time.sleep(.3);c=Client(host='127.0.0.1',port=23896,password=secret.read_text().strip())
 try:
  for command in ['appinstall check /bin/telnet; appinstall check /bin/telnetd','netheap2; free -b; status runtime']:
   rc,text=c.command(command,60);assert rc==0 and ('remaining=0' in text or command.startswith('appinstall'));rows.append(dict(command=command,status=rc,output=text))
 finally:c.close()
 python=str(root.parent/'Clarice-Network/work/research/venv/bin/python');log=(d/'peer.log').open('w')
 peer=subprocess.Popen([python,'tests/telnet/server.py','--bind','192.168.1.112','--peer','192.168.1.112','--port','23897'],stdout=log,stderr=log);log.close();time.sleep(1)
 type_('telnet 192.168.1.112 23897 2>/tmp/life-cancel.err\n');time.sleep(3);frame('connected');send('speed video');chord(55,47);send('speed fast');time.sleep(2)
 type_('echo $? >/tmp/life-cancel.rc\n');time.sleep(1);frame('cancelled')
 type_('telnet 192.168.1.112 23897 2>/tmp/life-close.err; echo $? >/tmp/life-close.rc\n');time.sleep(3);type_('close\n');time.sleep(3);frame('closed')
 type_('telnet 192.168.1.112 23898 2>/tmp/life-refused.err; echo $? >/tmp/life-refused.rc\n');time.sleep(4)
 type_('remote off; echo $? >/tmp/life-stop.rc; status runtime >/tmp/life-final\n');time.sleep(2);frame('final');send('speed video');chord(55,12);time.sleep(2)
finally:
 if peer:peer.terminate();peer.wait(timeout=5)
 if g.poll() is None:send('quit');g.wait(timeout=8)
hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs'];data=':System Folder:Clarice Data:tmp:'
for n in ['life-cancel.err','life-cancel.rc','life-close.err','life-close.rc','life-refused.err','life-refused.rc','life-stop.rc','life-final']:
 hfs(d/'system.hda',[f'hcopy -r "{data}{n}" /src/{out.relative_to(root)}/snow-{n}'])
for n,v in [('cancel','130\n'),('close','0\n'),('refused','1\n'),('stop','0\n')]:assert (out/f'snow-life-{n}.rc').read_text()==v,n
assert 'cleanup reported an error' not in (out/'snow-life-cancel.err').read_text()
assert 'remaining=0' in (out/'snow-life-final').read_text()
(out/'snow.json').write_text(json.dumps(rows,indent=2)+'\n');print('PASS normal68000 System6:12reconnects/auth negatives/imports/cancel130/no false warning/close0/refusal1/stop0/ownership0',flush=True)
