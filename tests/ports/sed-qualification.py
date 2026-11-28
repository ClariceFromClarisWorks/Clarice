"""Compare ordinary sealed sed and one candidate on a disposable 68000 Snow disk.

Run from the repo root after scripts/build-ports.sh. BASE points to a checkout
with the sealed 1982 build and the previously accepted combined-1981 fixtures.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import time
import uuid

root = Path.cwd()
base = Path(os.environ.get('BASE', root.parent/'Clarice-Main-SelfUpdate-Merge'))
seal = json.loads((base/'work/release/sealed.json').read_text())
assert seal['build'] == 2026111982
pins = json.loads(Path('outputs/terminal-layout-share/provenance.json').read_text())['environment']
seed = base/'work/terminal-phase2/combined-1981-utilities'
label = 'sedq-' + uuid.uuid4().hex[:6]
d = root/'work/terminal-phase2'/label
d.mkdir(parents=True)
out = root/'outputs/sed-literal'
out.mkdir(exist_ok=True)
subprocess.run(['cp','-c',pins['event_seed']['path'],d/'system.hda'],check=True)
shutil.copyfile(seed/'other.hda',d/'other.hda')
for src, name in [(base/'work/build/Clarice.bin','core.bin'), (base/'work/build/sed.clx','old'), (root/'work/build/sed.clx','new'), (seed/'heap-probe','qheap')]:
    shutil.copyfile(src,d/name)
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
assert sha(d/'core.bin') == seal['core']['sha256']
assert sha(d/'old') == next(r['sha256'] for r in seal['commands'] if r['name']=='sed')
assert sha(d/'old') != sha(d/'new')
hfs = runpy.run_path('tests/terminal-phase2/media.py')['hfs']
loc = '/src/' + str(d.relative_to(root))
tmp = ':System Folder:Clarice Data:tmp:'
inputs = ['old','new','qheap']
def put(name,data):
    (d/name).write_bytes(data)
    inputs.append(name)
cases = []
def case(label,variant,args,want,status):
    key = len(cases)
    cases.append((label,variant,args,want,status))
    return f'echo CASE {key}\ntime /tmp/{variant} {args} >/tmp/so{key}\necho rc=$?\nstatus runtime\n'
groups = []
for size in (1024,8192,32768,65536):
    data = b'alpha 12 beta 3\n'*(size//16)
    put(f'in{size}',data)
    for kind,expr,want in [('literal','s/alpha/delta/',data.replace(b'alpha',b'delta')),('capture',r's/\(alpha\) 12/\1 34/',data.replace(b' 12',b' 34'))]:
        groups.append(''.join(case(f'{kind}-{size}',v,f"'{expr}' /tmp/in{size}",want,0) for v in ('old','new','new','old','new','old')))
source = b'alpha alpha alphabet\nBeta alpha\n\nword apple 123\n'
checks = [
 ('global','s/alpha/<&>/g',source),('number','s/alpha/Z/2',source),('empty-prev','s/alpha/Z/;s//Y/g',source),
 ('addr','/alpha/,/Beta/s/alpha/X/g',source),('address-prev','/alpha/s//Q/',source),
 ('branch','s/alpha/Z/;t yes;d\n:yes\np',source),('empty-match','s/a*/Q/g',source),
 ('delim',r's#a\#b#x#g',b'a#b a#b\n'),('escape',r's/a\.b/Q/g',b'axb a.b\n'),
 ('newline','N;s/alpha/X/g;P;D',source),('anchors','s/^/B/;s/$/E/',source),
 ('utf','s/alpha/X/g',b'\xc3\xa9alpha\nalpha\xffalpha\n\xffalpha\nalpha\xc2\n'),
 ('bound','s/alpha/X/g',b'\n'.join(b'x'*n+b'alpha' for n in (249,250,251,252,253,255,256,257,1024,16384))),
 ('long-pattern','s/abcdefghijklmno/X/;s/abcdefghijklmnop/Y/',b'abcdefghijklmnop abcdefghijklmnop\n'),
 ('nul','s/alpha/X/g',b'a\x00alpha\nalpha\x00q\n'),('bad-re','s/[a/Z/',source),
 ('bad-ref',r's/alpha/\1/',source),('quantifier','s/[al]*pha/Z/g',source)
]
for j,(kind,expr,data) in enumerate(checks):
    put(f'body{j}',data)
    put(f'exp{j}',expr.encode()+b'\n')
    groups.append(''.join(case(kind,v,f'-f /tmp/exp{j} /tmp/body{j}',None,1 if kind.startswith('bad-') else 0) for v in ('old','new')))
put('huge',b'x'*420000+b'\n')
groups.append(''.join(case('exhaustion',v,"'s/x/Y/g' /tmp/huge",None,2) + case('after-oom',v,"-n '1s/alpha/A/p' /tmp/in1024",b'A 12 beta 3\n',0) for v in ('old','new')))
for j,script in enumerate(groups):
    put(f'b{j}',script.encode())
suite='\n'.join(f'sh /tmp/b{j}' for j in range(len(groups)))
put('suite',(suite+f"\n/tmp/qheap\necho COMPLETE '{label}'\n/tmp/qheap --flush\n").encode())
put('profile',b'sh /tmp/suite >/tmp/qresults 2>&1\n')
hfs(d/'system.hda',[f'hcopy -m {loc}/core.bin :Clarice']+[f'hcopy -r {loc}/{n} "{tmp}{n}"' for n in inputs if n!='profile']+[f'hcopy -r {loc}/profile ":System Folder:Clarice Data:etc:profile"'])
os.environ['P2_SNOW_CONTROLS']=pins['P2_SNOW_CONTROLS']['path']
sys.argv=['events',label]
c=runpy.run_path('tests/terminal-phase2/events.py')
send,chord,g=[c[x] for x in ('send','chord','g')]
try:
    time.sleep(3);send('speed video');send('click 409 226 2');time.sleep(.4);send('click 237 198 1');chord(55,31);send('speed fast')
    limit=time.monotonic()+1800
    while f'COMPLETE {label}\n'.encode() not in (d/'system.hda').read_bytes():
        assert g.poll() is None and time.monotonic()<limit
        time.sleep(1)
    send('speed video');chord(55,12);time.sleep(2)
finally:
    if g.poll() is None:
        send('quit');g.wait(timeout=10)
hfs(d/'system.hda',[f'hcopy -r "{tmp}qresults" {loc}/results']+[f'hcopy -r "{tmp}so{i}" {loc}/so{i}' for i in range(len(cases))])
raw=(d/'results').read_text()
(out/'snow.txt').write_text(raw)
blocks=re.split('^CASE ',raw,flags=re.M)[1:]
assert len(blocks)==len(cases)
rows=[]
for i,(block,(name,v,args,want,status)) in enumerate(zip(blocks,cases)):
    assert int(block.splitlines()[0])==i
    rc=int(re.search(r'^rc=(\d+)',block,re.M)[1])
    m={k:int(x) for k,x in re.findall(r'([\w-]+)=(\d+)',re.search(r'^Runtime: (.*)',block,re.M)[1])}
    data=(d/f'so{i}').read_bytes()
    rows.append(dict(name=name,variant=v,args=args,status=rc,sha256=hashlib.sha256(data).hexdigest(),bytes=len(data),**m))
    if want is not None: assert data==want,(i,name)
    assert rc==status or (name.startswith('bad-') and rc!=0),(i,name,rc)
    assert m['remaining']==0
for name in set(r['name'] for r in rows):
    assert len({(r['sha256'],r['status']) for r in rows if r['name']==name})==1,name
(out/'snow.json').write_text(json.dumps(rows,indent=1)+'\n')
print(label,len(rows),'checked')
