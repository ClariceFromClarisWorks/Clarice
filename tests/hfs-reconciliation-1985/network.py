"""Combined ordinary Core/service/client on a private cloned System6 Snow disk."""
from pathlib import Path
import subprocess,os,sys,json,time,runpy,secrets,hashlib,re,socket
root=Path.cwd();label='hfs-1985-network';d=root/'work'/label;d.mkdir(exist_ok=False);out=root/'outputs/hfs-reconciliation-1985';rows=[]
source=root.parent/'Clarice-Network-Reliability/work/follow'
for src,dst in [('system.hda','system.hda'),('B.hda','other.hda')]:subprocess.run(['cp','-c',source/src,d/dst],check=True)
secret=secrets.token_hex(12);(d/'secret').write_text(secret);(d/'secret').chmod(0o600);salt=secrets.token_bytes(16)
(d/'config').write_text('CLARICE-TELNET-1 10.0.0.1 2323 32 '+salt.hex()+' '+hashlib.pbkdf2_hmac('sha256',secret.encode(),salt,32).hex()+'\n');(d/'config').chmod(0o600)
(d/'profile').write_text('export PATH=/bin:/usr/bin\ntelnetd\necho ready >/tmp/hfs-net-ready\n')
seal=json.loads((root/'work/release/sealed.json').read_text());hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs'];data=':System Folder:Clarice Data:';loc='/src/work/'+label
steps=[f'hcopy -m /src/work/build/Clarice.bin :Clarice',f'hcopy -r {loc}/profile "{data}etc:profile"',f'hcopy -r {loc}/config "{data}etc:clarice:telnet.conf"',f'hcopy -r /src/work/remote-sessions/telnetd.clx "{data}bin:telnetd"']
steps.extend(f'hcopy -r /src/work/build/{c["image"]}.clx "{data}bin:{c["name"]}"' for c in seal['commands'])
hfs(d/'system.hda',steps)
rom='/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM'
env={**os.environ,'SNOW_TELNET_FORWARD':'23885,10.0.0.2:2323'}
g=subprocess.Popen([str(root/'work/managed-1983/net'),rom,str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'),env=env)
def send(s):
 g.stdin.write(s+'\n');g.stdin.flush();assert g.stdout.readline().strip()=='ok' or s=='quit'
def chord(a,b):
 for s in ('down '+str(a),'down '+str(b),'up '+str(b),'up '+str(a)):send(s)
codes=dict(zip('abcdefghijklmnopqrstuvwxyz',[0,11,8,2,14,3,5,4,34,38,40,37,46,45,31,35,12,15,1,17,32,9,13,7,16,6]));codes.update(dict(zip('0123456789',[29,18,19,20,21,23,22,26,28,25])));codes.update({' ':49,'.':47,'/':44,';':41,'-':27,'\n':36})
def type_(s):
 send('speed video')
 for c in s:
  if c in '$?>':chord(56,{'$':21,'?':44,'>':47}[c])
  else:send('key '+str(codes[c]))
 send('speed fast')
def frame(name):send('frame '+str(d/(name+'.ppm')))
sys.path.insert(0,str(root/'tests/remote-sessions'));from client import Client
peers=[]
try:
 time.sleep(4);send('speed video');send('click 365 107 1');chord(55,31);send('speed fast');time.sleep(4);frame('started')
 subprocess.run([sys.executable,'tests/sha-bounded/logins.py','--host','127.0.0.1','--port','23885','--password-file',str(d/'secret'),'--output',str(out/'network-logins.json')],check=True)
 c=Client(23885,secret)
 try:
  for command,expected in [('echo live | cat | tr a-z A-Z','LIVE'),('ls -lah /tmp; status runtime','remaining=0'),('netheap2; free -b; status runtime','remaining=0')]:
   rc,text=c.command(command,90);assert rc==0 and expected in text,(command,rc,text);rows.append(dict(command=command,status=rc,output=text))
  c.t.write(b'while true; do :; done\r\n');time.sleep(.3);c.t.write(b'\x03');answer=c.t.read_until(b' > ',30);assert b'^C' in answer
  rc,text=c.command('test "$?" -eq 130; echo recovered; status runtime');assert rc==0 and 'remaining=0' in text;rows.append(dict(test='remote ETX cancellation and prompt recovery',status=rc,output=text))
 finally:c.close()
 time.sleep(1);c=Client(23885,secret);rc,text=c.command('echo reconnected; netheap2; status runtime');assert rc==0 and 'remaining=0' in text;rows.append(dict(test='disconnect/rearm',status=rc,output=text));c.close()
 subprocess.run([sys.executable,'tests/private-lan-auth/negative.py','--host','127.0.0.1','--port','23885','--password-file',str(d/'secret'),'--output',str(out/'network-negative.json')],check=True)
 # Outbound normal client is exercised through its local terminal, not a remote
 # nested terminal. The independent libtelnet3 peer closes normally after NVT.
 python=str(root.parent/'Clarice-Network/work/research/venv/bin/python')
 f=(d/'outbound-peer.log').open('w');peers.append(subprocess.Popen([python,'tests/telnet/server.py','--bind','192.168.1.112','--peer','192.168.1.112','--port','23887','--auto-close'],stdout=f,stderr=f));f.close();time.sleep(1)
 type_('telnet 192.168.1.112 23887; echo $? >/tmp/hfs-outbound\n');time.sleep(6);frame('outbound')
 type_('telnet 192.168.1.112 23888; echo $? >/tmp/hfs-refused\n');time.sleep(5)
 type_('remote off; echo $? >/tmp/hfs-net-off; status runtime >/tmp/hfs-net-final\n');time.sleep(3);frame('recovered');send('speed video');chord(55,12);time.sleep(2)
finally:
 for p in peers:p.terminate();p.wait(timeout=5)
 if g.poll() is None:send('quit');g.wait(timeout=8)
for n in ['hfs-outbound','hfs-refused','hfs-net-off','hfs-net-final']:
 hfs(d/'system.hda',[f'hcopy -r "{data}tmp:{n}" /src/outputs/hfs-reconciliation-1985/{n}'])
for n,val in [('hfs-outbound','0\n'),('hfs-refused','1\n'),('hfs-net-off','0\n')]:assert (out/n).read_text()==val,n
assert 'remaining=0' in (out/'hfs-net-final').read_text()
(out/'network.json').write_text(json.dumps(dict(build=seal['build'],core=seal['core'],service_sha256=hashlib.sha256((root/'work/remote-sessions/telnetd.clx').read_bytes()).hexdigest(),rows=rows,outbound_status=0,refused_status=1,remote_off_status=0),indent=2)+'\n')
print('PASS protected logins/rejections, shell/HFS/pipeline, cancel, reconnect, outbound NVT and refusal, remote off and cleanup')
