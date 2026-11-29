"""Explicit SEControl-driven native outbound checks after the first inspected run."""
from pathlib import Path
import subprocess,json,time
r=Path.cwd();ctl=['python3','tools/se-control/control.py','--socket','work/activation-1986/control.sock'];rows=[];peer=r/'work/physical-1986/telnet-peer.txt'
def call(*args):
 p=subprocess.run(ctl+list(args),text=True,capture_output=True,timeout=180);assert p.returncode==0,p.stdout+p.stderr
 data=json.loads(p.stdout);assert data.get('ok');rows.append({'arguments':args,'result':data});(r/'outputs/physical-1986/outbound-control.json').write_text(json.dumps(rows,indent=2)+'\n')
def type_(s,prefix=True):call('type',(' ' if prefix else '')+s,'--enter');time.sleep(.5)
def events():return [json.loads(x) for x in peer.read_text().splitlines() if x.startswith('{')]
def connections():return sum(x.get('event')=='connected' for x in events())
def wait_connection(n):
 end=time.monotonic()+20
 while connections()<=n:
  assert time.monotonic()<end,'peer not reached';time.sleep(.3)
 time.sleep(1)
for i in [2,3]:
 n=connections();type_(f'telnet 192.168.1.112 8128 2>/tmp/accept1986/local-cancel{i}.err');wait_connection(n)
 call('key','cmd+.');time.sleep(1);type_(f'echo $? >/tmp/accept1986/local-cancel{i}.rc');print('cancel',i,flush=True)
n=connections();type_('telnet 192.168.1.112 8128 2>/tmp/accept1986/local-close.err');wait_connection(n)
type_('echo SE1986-REMOTE',False);assert any(x.get('event')=='command' and x.get('text')=='echo SE1986-REMOTE' for x in events())
call('key','ctrl+c');time.sleep(1);assert any(x.get('event')=='interrupt' for x in events())
type_('close',False);time.sleep(2);type_('echo $? >/tmp/accept1986/local-close.rc')
type_('telnet 192.168.1.112 8129 2>/tmp/accept1986/local-refused.err; echo $? >/tmp/accept1986/local-refused.rc');time.sleep(2)
type_('/tmp/accept1986/telnetd');time.sleep(2);call('shot','outputs/physical-1986/outbound-returned.png');print('PASS control sequence; collect/assert statuses and stderr separately',flush=True)
