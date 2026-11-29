"""Execute mounted-repository upgrade on an isolated System6 Snow clone only."""
from pathlib import Path
import subprocess,runpy,time,json,struct,hashlib,sys
r=Path.cwd();m=r.parent/'Clarice-Main-SelfUpdate-Merge';d=r/'work/development-1986/update-snow';d.mkdir(parents=True,exist_ok=False)
out=r/'outputs/development-1986/update-snow';out.mkdir(parents=True)
sys.path.insert(0,str(r/'scripts'));import release,repository
seal=release.verified(r);src=r/'work/development-1986/distribution/repository';index,rows=repository.verified_repository(src)
hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs'];base=':System Folder:Clarice Data:';local='/src/work/development-1986/update-snow/'
for source,target in [(m/'work/managed-1983/base.hda','system.hda'),(m/'work/managed-1983/newB.hda','other.hda')]:subprocess.run(['cp','-c',str(source),str(d/target)],check=True)
hfs(d/'other.hda',['hmkdir :Repository']+[f'hcopy -r /src/{src.relative_to(r)}/{f.name} :Repository:{f.name}' for f in src.iterdir()])
url='/mnt/Perf/Repository/index.txt'
script=f'''if test -f /tmp/dev86-start; then
clarice update --check --source {url} >/tmp/dev86-check 2>&1
echo $? >/tmp/dev86-checkrc
for name in {' '.join(x['name'] for x in seal['commands'])}; do appinstall check /bin/$name; echo CHECK-$name:$?; done >/tmp/dev86-tools 2>&1
printf 'alpha alpha\\n' | sed 's/alpha/Z/2' >/tmp/dev86-sed
wc --help >/tmp/dev86-wc-help
tr --help >/tmp/dev86-tr-help
printf 'a b\\n' | wc -lw >/tmp/dev86-wc
status runtime >/tmp/dev86-runtime
free -b >/tmp/dev86-memory
echo dev86-finished >/tmp/dev86-end
else
echo started >/tmp/dev86-start
clarice update -y --source {url} >/tmp/dev86-update 2>&1
echo $? >/tmp/dev86-rc
fi
'''
(d/'script').write_text(script);(d/'profile').write_text('sh /tmp/dev86-script\n')
hfs(d/'system.hda',[f'hcopy -r {local}profile "{base}etc:profile"',f'hcopy -r {local}script "{base}tmp:dev86-script"'])
exe=m/'work/managed-1983/net';rom='/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM'
g=subprocess.Popen([str(exe),rom,str(d/'system.hda'),str(d/'other.hda')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,stderr=(d/'snow.log').open('w'))
def send(s):
 g.stdin.write(s+'\n');g.stdin.flush();reply=g.stdout.readline().strip();assert reply=='ok' or s=='quit',(s,reply)
try:
 time.sleep(4)
 for s in ['speed video','click 365 107 1','down 55','down 31','up 31','up 55','speed fast']:send(s)
 deadline=time.monotonic()+180
 while b'dev86-finished\n' not in (d/'system.hda').read_bytes():
  assert time.monotonic()<deadline,'mounted upgrade completion timed out'
  assert g.poll() is None,'Snow exited unexpectedly'
  time.sleep(.5)
 send('frame '+str(out/'finished.ppm'))
 for s in ['speed video','down 55','down 12','up 12','up 55']:send(s)
 time.sleep(2)
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
files=['dev86-check','dev86-checkrc','dev86-tools','dev86-sed','dev86-runtime','dev86-memory','dev86-update','dev86-wc-help','dev86-tr-help','dev86-wc']
commands=[f'hcopy -r "{base}tmp:{n}" /src/{out.relative_to(r)}/{n}' for n in files]
commands += [f'hcopy -r "{base}etc:clarice:installed.catalog" {local}installed.catalog',f'hcopy -m :Clarice {local}Clarice.bin']
commands += [f'hcopy -r "{base}bin:{x["name"]}" {local}{x["name"]}' for x in seal['commands']]
hfs(d/'system.hda',commands)
runpy.run_path('tests/development-1986/verify-update.py')
