"""Combined normal Core + all sealed utilities, disposable System6 Snow only."""
from pathlib import Path
import json,os,runpy,subprocess,sys,time,re,uuid,random,hashlib,shutil
root=Path.cwd();label='combined-1985-utilities';out=root/'outputs/hfs-reconciliation-1985';ev=out/'utilities';ev.mkdir(parents=True,exist_ok=False)
release=runpy.run_path('scripts/release.py')['verified'](root)
assert release['build']==2026111985 and len(release['commands'])==50
assert 'less' not in {r['name'] for r in release['commands']}
pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment'];os.environ['P2_SNOW_CONTROLS']=pins['P2_SNOW_CONTROLS']['path']
d=root/'work/terminal-phase2'/label;d.mkdir(parents=True,exist_ok=False)
subprocess.run(['cp','-c',pins['event_seed']['path'],str(d/'system.hda')],check=True)
shutil.copyfile(root/'work/build/Clarice.bin',d/'Clarice.bin');(d/'other.hda').write_bytes(bytes(1024*1024))
stage=d/'tools';stage.mkdir();rows=release['commands']
for r in rows:
 src=root/f'work/build/{r["image"]}.clx';data=src.read_bytes();assert hashlib.sha256(data).hexdigest()==r['sha256'];(stage/r['name']).write_bytes(data)
# Already accepted disposable heap/volume-flush probe; no new build required.
probe=root.parent/'Clarice-Userland-Production/work/userland-acceptance/heap.clx'
shutil.copyfile(probe,d/'heap-probe')
rng=random.Random(1980)
for size in [1024,65536]:(d/f'input-{size}').write_bytes(b''.join(f'{rng.randrange(2000):07}\n'.encode() for _ in range(size//8)))
marker=uuid.uuid4().hex
script='echo BEGIN\n/tmp/heap-probe\n'
script+='for name in '+' '.join(r['name'] for r in rows)+'; do appinstall check /tmp/combined-tools/$name; echo check-$name:$?; done\n'
script+='for trial in 0 1 2; do /tmp/combined-tools/sort -n /tmp/input-1024 >/tmp/small-$trial; echo small-$trial:$?; status runtime; done\n'
script+='for mode in plain numeric; do opts=; if [ "$mode" = numeric ]; then opts=-n; fi; echo MEASURE-$mode; time /tmp/combined-tools/sort $opts /tmp/input-65536 >/tmp/large-$mode; echo large-$mode:$?; status runtime; /tmp/combined-tools/sort -c $opts /tmp/large-$mode; echo checked-$mode:$?; done\n'
script+='echo combined | /tmp/combined-tools/cat | /tmp/combined-tools/tr a-z A-Z\nstatus runtime\n/tmp/heap-probe\necho DONE\necho COMPLETE '+repr(marker)+'\n/tmp/heap-probe --flush\n'
(d/'script').write_text(script);(d/'profile').write_text('sh /tmp/combined-check >/tmp/combined-results 2>&1\n')
media=runpy.run_path('tests/terminal-phase2/media.py');hfs=media['hfs'];local='/src/work/terminal-phase2/'+label
hfs(d/'system.hda',[f'hcopy -m {local}/Clarice.bin :Clarice','hmkdir ":System Folder:Clarice Data:tmp:combined-tools"',*[f'hcopy -r {local}/tools/{r["name"]} ":System Folder:Clarice Data:tmp:combined-tools:{r["name"]}"' for r in rows],*[f'hcopy -r {local}/{name} ":System Folder:Clarice Data:tmp:{name}"' for name in ['heap-probe','input-1024','input-65536']],f'hcopy -r {local}/script ":System Folder:Clarice Data:tmp:combined-check"',f'hcopy -r {local}/profile ":System Folder:Clarice Data:etc:profile"'])
subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(root)+':/src',media['IMAGE'],'hformat','-l','Combined',local+'/other.hda'],check=True)
sys.argv=['events.py',label];c=runpy.run_path('tests/terminal-phase2/events.py');send=c['send'];shot=c['shot'];chord=c['chord'];g=c['g']
try:
 time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast')
 deadline=time.monotonic()+480
 while ('COMPLETE '+marker+'\n').encode() not in (d/'system.hda').read_bytes():
  if time.monotonic()>deadline:shot('timeout');raise RuntimeError('combined completion timeout')
  if g.poll() is not None:raise RuntimeError('guest exited early')
  time.sleep(1)
 send('speed video');shot('completed');chord(55,12);time.sleep(2)
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
names=['combined-results']+[f'small-{i}' for i in range(3)]+['large-plain','large-numeric']
hfs(d/'system.hda',[*[f'hcopy -r ":System Folder:Clarice Data:tmp:{name}" {local}/{name}' for name in names],f'hls -1 ":System Folder:Clarice Data:tmp" >{local}/tmp-files.txt'])
for name in names+['tmp-files.txt','completed.png']:shutil.copyfile(d/name,ev/name)
s=(ev/'combined-results').read_text();assert s.startswith('BEGIN\n') and 'DONE\n' in s and 'COMBINED\n' in s
for r in rows:assert 'check-'+r['name']+':0\n' in s,r['name']
for i in range(3):assert f'small-{i}:0\n' in s
for mode in ['plain','numeric']:assert f'large-{mode}:0\n' in s and f'checked-{mode}:0\n' in s
for name in names[1:]:
 size=1024 if name.startswith('small') else 65536
 expected=b''.join(line+b'\n' for line in sorted((d/f'input-{size}').read_bytes().splitlines()))
 assert (ev/name).read_bytes()==expected,name
assert s.count('remaining=0')==6
assert 'clarice-sort-' not in (ev/'tmp-files.txt').read_text()
heaps=[dict(zip(['application','largest','system','system_largest'],map(int,x))) for x in re.findall(r'HEAP application=(\d+) largest=(\d+) system=(\d+) system-largest=(\d+)',s)]
assert len(heaps)==2 and heaps[0]['system']==heaps[1]['system']
result=dict(build=release['build'],sealed_identity=release['identity'],core=release['core'],validated_commands=rows,heaps=heaps,outputs={name:hashlib.sha256((ev/name).read_bytes()).hexdigest() for name in names[1:]},remaining_zero=6,temporary_files=0)
(ev/'verification.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS combined normal1985 Core validates50 sealed tools; 64KiB lexical/numeric exact; repeat, checks, pipeline, native heap/cleanup')
