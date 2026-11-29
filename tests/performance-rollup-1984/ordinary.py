from pathlib import Path
import sys,subprocess,struct,runpy,time,os
r=Path.cwd();m=r.parent/'Clarice-Main-SelfUpdate-Merge';name=sys.argv[1];build=sys.argv[2];w=r/'work';d=w/name;d.mkdir();out=r/'outputs/performance-rollup-1984';media=runpy.run_path('tests/terminal-phase2/media.py');hfs=media['hfs'];loc='/src/work/'+name+'/'
def clone(source,dest):subprocess.run(['cp','-c',source,dest],check=True)
clone(m/'work/managed-1983/base.hda',d/'system.hda')
clone(m/'work/managed-1983/newB.hda',d/'other.hda')
subprocess.run(['docker','run','--rm','--platform','linux/amd64','--network','none','-v',str(r)+':/src',media['IMAGE'],'hformat','-l','Macintosh SE',loc+'other.hda','1'],check=True)
(d/'verify').write_bytes((r/'tests/performance-rollup-1984/verify').read_bytes())
hfs(d/'other.hda',['hmkdir ":SE Startup AB"',f'hcopy -r {loc}verify ":SE Startup AB:verify"'])
(d/'co8').write_bytes(b'alpha 12 beta 3\n'*512);(d/'co64').write_bytes((d/'co8').read_bytes()*8)
(d/'cowrites').write_text("echo begin >/tmp/cofile\n"+"echo alpha >>/tmp/cofile\n"*100)
(d/'sed').write_bytes((m/'work/build/sed.clx').read_bytes());(d/'empty').write_text('')
(d/'verifydriver').write_text('sh "/mnt/Macintosh SE/SE Startup AB/verify" >/tmp/csab/before-verify.txt 2>&1\n')
ordinary=[]
for trial in range(3):
 for i,cmdline in enumerate(["sh /tmp/shortpwd","sh /tmp/shortbase","sh /tmp/shortls",'sh /tmp/verifydriver', "sh /tmp/cowrites","sort /tmp/co8","sort /tmp/co64","sed s/alpha/delta/g /tmp/co8","awk '{print $1}' /tmp/co8","grep -F alpha /tmp/co8"]):
  ordinary+=['echo CASE '+str(trial)+' '+str(i),'time '+cmdline+' >/tmp/ordinary-output','echo status:$?']
for file,command in [('shortpwd','pwd'),('shortbase','basename /tmp/foo'),('shortls','ls /tmp/ctdir')]:
 (d/file).write_text("for a in 1 2 3 4 5 6 7 8 9 10; do "+command+"; done\n")
(d/'ord').write_text('\n'.join(ordinary)+'\nstatus runtime\nfree\necho ORDINARY-END\n');(d/'empty').write_text('sh /tmp/ord >"/mnt/Macintosh SE/ordinary-results" 2>&1\n')
hfs(d/'system.hda',[f'hcopy -m /src/work/{build}/Clarice.bin :Clarice',f'hcopy -r {loc}sed ":System Folder:Clarice Data:bin:sed"',f'hcopy -r {loc}empty ":System Folder:Clarice Data:etc:profile"','hmkdir ":System Folder:Clarice Data:tmp:ctdir"','hmkdir ":System Folder:Clarice Data:tmp:csab"',*[f'hcopy -r {loc}{n} ":System Folder:Clarice Data:tmp:{n}"' for n in ('cowrites','co8','co64','verifydriver','shortpwd','shortbase','shortls','ord')]])
if 'single' in name:
 b=bytearray((d/'system.hda').read_bytes());i=96*512+0x5a;assert b[i:i+12]==b'\x0bMultiFinder';b[i:i+16]=struct.pack('16p',b'Finder');(d/'system.hda').write_bytes(b)
g=subprocess.Popen([str(m/'work/managed-1983/net'),'/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM',str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'))
def cmd(s):g.stdin.write(s+'\n');g.stdin.flush();g.stdout.readline()
def shot():cmd('frame '+str(d/'screen.ppm'));subprocess.run(['sips','-s','format','png',d/'screen.ppm','--out',d/'screen.png'],stdout=subprocess.DEVNULL)
try:
 time.sleep(5);shot()
 for x in ['speed video','click 365 107 1','down 55','down 31','up 31','up 55','speed fast']:cmd(x)
 start=time.monotonic()
 while b'\nORDINARY-END\n' not in (d/'other.hda').read_bytes():
  if g.poll()!=None or time.monotonic()-start>1700:raise RuntimeError('suite timeout')
  if (d/'input').exists():
   for l in (d/'input').read_text().splitlines():cmd(l)
   (d/'input').unlink()
  time.sleep(4);shot()
 time.sleep(1);shot();cmd('speed video');cmd('down 55');cmd('down 12');cmd('up 12');cmd('up 55');time.sleep(2)
finally:cmd('quit');g.wait()
raw=(d/'other.hda').read_bytes()
start=raw.index(b'CASE 0 0\nreal ')
stop=raw.index(b'ORDINARY-END\n',start)+13
data=raw[start:stop]
import re
assert re.findall(rb'CASE (\d+) (\d+)\nreal [\d.]+ s\nstatus:0\n',data)==[(str(i).encode(),str(j).encode()) for i in range(3) for j in range(10)] and b'remaining=0' in data and len(data)<5000
(r/'outputs/performance-rollup-1984'/('ordinary-'+name+'.txt')).write_bytes(data)

hfs(d/"system.hda",[f'hcopy -r ":System Folder:Clarice Data:tmp:csab:before-verify.txt" {loc}verify-result'])
(out/(name+"-verify.txt")).write_bytes((d/"verify-result").read_bytes())
