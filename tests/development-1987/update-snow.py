"""Execute mounted-repository upgrade on an isolated System6 Snow clone only."""
from pathlib import Path
import subprocess,runpy,time,json,struct,hashlib,sys
r=Path.cwd();m=r.parent/'Clarice-Main-SelfUpdate-Merge';d=r/'work/development-1987/update-snow';d.mkdir(parents=True,exist_ok=False)
out=r/'outputs/development-1987/update-snow';out.mkdir(parents=True)
sys.path.insert(0,str(r/'scripts'));import release,repository
seal=release.verified(r);src=r/'work/development-1987/repository-local';index,rows=repository.verified_repository(src)
hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs'];base=':System Folder:Clarice Data:';local='/src/work/development-1987/update-snow/'
for source,target in [(r.parent/'Clarice-Dev-1986/work/development-1986/update-snow/system.hda','system.hda'),(m/'work/managed-1983/newB.hda','other.hda')]:subprocess.run(['cp','-c',str(source),str(d/target)],check=True)
# Verify the stopped source is the accepted1986 Core before any update.
hfs(d/'system.hda',[f'hcopy -m :Clarice {local}before-Core.bin'])
def core_forks(p):
 b=p.read_bytes();dl,rl=struct.unpack_from('>II',b,83);off=128+(dl+127)//128*128;rs=b[off:off+rl];return b[65:73],b[128:128+dl],rs[:16]+rs[128:]
assert core_forks(d/'before-Core.bin')==core_forks(r.parent/'Clarice-Dev-1986/work/build/Clarice.bin')
hfs(d/'other.hda',['hmkdir :Repository']+[f'hcopy -r /src/{src.relative_to(r)}/{f.name} :Repository:{f.name}' for f in src.iterdir()])
url='/mnt/Perf/Repository/index.txt'
script=f'''if test -f /tmp/dev87-start; then
clarice update --check --source {url} >/tmp/dev87-check 2>&1
echo $? >/tmp/dev87-checkrc
for name in {' '.join(x['name'] for x in seal['commands'])}; do appinstall check /bin/$name; echo CHECK-$name:$?; done >/tmp/dev87-tools 2>&1
printf 'alpha alpha\\n' | sed 's/alpha/Z/2' >/tmp/dev87-sed
wc --help >/tmp/dev87-wc-help
tr --help >/tmp/dev87-tr-help
printf 'a b\\n' | wc -lw >/tmp/dev87-wc
status runtime >/tmp/dev87-runtime
free -b >/tmp/dev87-memory
echo dev87-finished >/tmp/dev87-end
else
echo started >/tmp/dev87-start
clarice update -y --source {url} >/tmp/dev87-update 2>&1
echo $? >/tmp/dev87-rc
fi
'''
(d/'script').write_text(script);(d/'profile').write_text('sh /tmp/dev87-script\n')
hfs(d/'system.hda',[f'hcopy -r {local}profile "{base}etc:profile"',f'hcopy -r {local}script "{base}tmp:dev87-script"'])
exe=m/'work/managed-1983/net';rom='/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM'
g=subprocess.Popen([str(exe),rom,str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'))
def send(s):
 g.stdin.write(s+'\n');g.stdin.flush();reply=g.stdout.readline().strip();assert reply=='ok' or s=='quit',(s,reply)
try:
 time.sleep(4)
 for s in ['speed video','click 365 107 1','down 55','down 31','up 31','up 55','speed fast']:send(s)
 deadline=time.monotonic()+300
 while b'dev87-finished\n' not in (d/'system.hda').read_bytes():
  assert time.monotonic()<deadline,'mounted upgrade completion timed out'
  assert g.poll() is None,'Snow exited unexpectedly'
  time.sleep(.5)
 send('frame '+str(out/'finished.ppm'))
 for s in ['speed video','down 55','down 12','up 12','up 55']:send(s)
 time.sleep(2)
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
files=['dev87-check','dev87-checkrc','dev87-tools','dev87-sed','dev87-runtime','dev87-memory','dev87-update','dev87-wc-help','dev87-tr-help','dev87-wc']
commands=[f'hcopy -r "{base}tmp:{n}" /src/{out.relative_to(r)}/{n}' for n in files]
commands += [f'hcopy -r "{base}etc:clarice:installed.catalog" {local}installed.catalog',f'hcopy -m :Clarice {local}Clarice.bin']
commands += [f'hcopy -r "{base}bin:{x["name"]}" {local}{x["name"]}' for x in seal['commands']]
hfs(d/'system.hda',commands)
runpy.run_path('tests/development-1987/verify-update.py')
