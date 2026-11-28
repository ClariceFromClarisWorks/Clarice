"""Real Core loader smoke on a disposable clone; no physical/published access."""
from pathlib import Path
import argparse, json, os, runpy, shutil, subprocess, sys, time, re, random, uuid
p=argparse.ArgumentParser()
p.add_argument('--core',type=Path,required=True)
p.add_argument('--out',type=Path,required=True)
p.add_argument('--seed',type=Path)
p.add_argument('--sort',type=Path,default=Path('work/build/sort-netbsd.clx'))
p.add_argument('--less',type=Path,help='Optional isolated pager candidate')
p.add_argument('--baseline-sort',type=Path)
p.add_argument('--heap-probe',type=Path)
a=p.parse_args();root=Path.cwd();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment']
os.environ.setdefault('P2_SNOW_CONTROLS',pins['P2_SNOW_CONTROLS']['path'])
seed=a.seed or Path(pins['event_seed']['path'])
# Existing controls expect private terminal-phase2 fixtures. Each invocation is unique.
label='userland-'+out.name
assert re.fullmatch(r'[a-z0-9-]+',label)
d=root/'work/terminal-phase2'/label;d.mkdir(parents=True,exist_ok=False)
subprocess.run(['cp','-c',str(seed),str(d/'system.hda')],check=True)
shutil.copyfile(a.core,d/'Clarice.bin')
shutil.copyfile(a.sort,d/'sort-candidate')
if a.less:shutil.copyfile(a.less,d/'less-candidate')
(d/'other.hda').write_bytes(bytes(1024*1024))
(d/'text').write_text(''.join(f'line {i:04} text here\n' for i in range(200)))
(d/'sort-input').write_text('b 2\na 10\nC 1\na 2\nb 2\n')
staged=['sort-candidate','text','sort-input']
if a.less:staged.append('less-candidate')
results=[]
if a.heap_probe:shutil.copyfile(a.heap_probe,d/'heap-probe');staged.append('heap-probe')
if a.baseline_sort:
 shutil.copyfile(a.baseline_sort,d/'sort-baseline');staged.append('sort-baseline')
 rng=random.Random(1979)
 for size in (1024,8192,16384,65536):
  name='input-'+str(size);(d/name).write_bytes(b''.join(f'{rng.randrange(2000):07}\n'.encode() for _ in range(size//8)));staged.append(name)
script='echo BEGIN\n'
for name in (['sort','less'] if a.less else ['sort']):script+=f'appinstall check /tmp/{name}-candidate\necho check-{name}:$?\n/tmp/{name}-candidate --help >/tmp/{name}-help\necho help-{name}:$?\n'
script+='free\n'
if a.heap_probe:script+='/tmp/heap-probe\n'
for i in range(3):
 script+=f'/tmp/sort-candidate -n -k2,2 /tmp/sort-input >/tmp/sorted-{i}\necho sort-{i}:$?\n'
 if a.less:script+=f'/tmp/less-candidate /tmp/sort-input >/tmp/copied-{i}\necho less-copy-{i}:$?\n'
if a.baseline_sort:
 for size in (1024,8192,16384,65536):
  for mode in ['plain','numeric']:
   for trial in range(3):
    for tool in ['baseline','candidate']:results.append((f'{tool}-{size}-{mode}-{trial}',size))
 # Keep the driver AST small: do not consume the guest heap with 48 unrolled commands.
 script+="for size in 1024 8192 16384 65536; do for mode in plain numeric; do opts=; if [ \"$mode\" = numeric ]; then opts=-n; fi; for trial in 0 1 2; do for tool in baseline candidate; do tag=$tool-$size-$mode-$trial; echo MEASURE $tag; time /tmp/sort-$tool $opts /tmp/input-$size >/tmp/$tag; echo result:$?; status runtime; done; done; done; done\n"
script+='free\n'
if a.heap_probe:script+='/tmp/heap-probe\n'
marker=uuid.uuid4().hex
script+='status runtime\necho DONE\necho USERLAND '+repr(marker)+'\n'
if a.heap_probe:script+='/tmp/heap-probe --flush\n'
(d/'script').write_text(script);(d/'profile').write_text('sh /tmp/userland-check >/tmp/userland-results 2>&1\n')
media=runpy.run_path('tests/terminal-phase2/media.py');hfs=media['hfs'];local='/src/'+str(d.relative_to(root))
hfs(d/'system.hda',[f'hcopy -m {local}/Clarice.bin :Clarice',*[f'hcopy -r {local}/{name} ":System Folder:Clarice Data:tmp:{name}"' for name in staged],f'hcopy -r {local}/script ":System Folder:Clarice Data:tmp:userland-check"',f'hcopy -r {local}/profile ":System Folder:Clarice Data:etc:profile"'])
image=media['IMAGE']
subprocess.run(['docker','run','--rm','--pull','never','--platform','linux/amd64','--network','none','-v',str(root)+':/src',image,'hformat','-l','Userland',local+'/other.hda'],check=True)
sys.argv=['events.py',label];controls=runpy.run_path('tests/terminal-phase2/events.py');send=controls['send'];shot=controls['shot'];chord=controls['chord'];g=controls['g']
try:
 time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast')
 deadline=time.monotonic()+(900 if a.baseline_sort else 180)
 while time.monotonic()<deadline:
  if ('USERLAND '+marker+'\n').encode() in (d/'system.hda').read_bytes():break
  if g.poll() is not None:raise RuntimeError('guest exited early')
  time.sleep(1)
 else:raise RuntimeError('guest completion timeout')
 send('speed video');shot('completed');chord(55,12);time.sleep(2)
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
names=['userland-results','sort-help']+(['less-help'] if a.less else [])+[f'{kind}-{i}' for kind in (['sorted','copied'] if a.less else ['sorted']) for i in range(3)]+[tag for tag,_ in results]
hfs(d/'system.hda',[f'hcopy -r ":System Folder:Clarice Data:tmp:{n}" {local}/{n}' for n in names])
for name in names:shutil.copyfile(d/name,out/name)
shutil.copyfile(d/'completed.png',out/'completed.png')
s=(out/'userland-results').read_text();assert s.startswith('BEGIN\n') and 'DONE\n' in s and 'remaining=0' in s
for name in (['sort','less'] if a.less else ['sort']):
 assert 'check-'+name+':0\n' in s and 'help-'+name+':0\n' in s
for i in range(3):
 assert f'sort-{i}:0\n' in s
 if a.less:
  assert f'less-copy-{i}:0\n' in s
  assert (out/f'copied-{i}').read_bytes()==(d/'sort-input').read_bytes()
 assert (out/f'sorted-{i}').read_bytes()==b'C 1\na 2\nb 2\nb 2\na 10\n'
print('PASS actual Core loading, help, numeric keys, repeated cleanup'+(' and redirected pager' if a.less else ''))

if results:
 checks=[]
 for tag,size in results:
  block=s.split('MEASURE '+tag+'\n',1)[1].split('MEASURE ',1)[0]
  status=int(re.search(r'result:(\d+)',block)[1]);got=(out/tag).read_bytes()
  want=b''.join(line+b'\n' for line in sorted((d/('input-'+str(size))).read_bytes().splitlines()))
  assert status or got==want,tag
  assert 'remaining=0' in block,tag
  checks.append(dict(tag=tag,status=status,verified=status==0 and got==want,metrics=block.split('Runtime:',1)[1].splitlines()[0]))
 (out/'sort-measurements.json').write_text(json.dumps(checks,indent=2))
