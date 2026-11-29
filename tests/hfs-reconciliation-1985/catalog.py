"""Matched File Manager fixtures; disposable normal 68000 Snow, no hardware."""
from pathlib import Path
import json,os,runpy,subprocess,sys,time,re,shutil
root=Path.cwd();kind,label,build,tools=sys.argv[1:5];out=root/'outputs/hfs-reconciliation-1985';lab=root/'work/hfs-reconciliation-1985'
pins=json.loads((root/'outputs/terminal-layout-share/provenance.json').read_text())['environment'];os.environ['P2_SNOW_CONTROLS']=(str(root.parent/'Clarice-Catalog-Speed/work/catalog-run/controlled') if kind=='normal' else pins['P2_SNOW_CONTROLS']['path'])
d=root/'work/terminal-phase2'/label;d.mkdir(parents=True,exist_ok=False)
for name in ('system.hda','other.hda'):subprocess.run(['cp','-c',lab/('other-partitioned.hda' if name=='other.hda' else name),d/name],check=True)
hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs'];data=':System Folder:Clarice Data:';loc='/src/'+str(d.relative_to(root))
if kind=='diag':script='selftest >/tmp/hfs-diagnostic\n'
else:
 script=''
 for trial in range(3):
  for n in (10,1000):
   for cmd in ('ls -1','ls -lah','find','du -a','du -s'):
    tag=cmd.replace(' ','_')+'-'+str(n)
    script+=f'echo MEASURE {tag}\ntime {cmd} /tmp/completion/n{n} >/tmp/{tag}\necho rc=$?\nstatus runtime\n'
  for i,pat in enumerate(('e000[01]','e099[89]','absent*','e0000*')):
   script+=f'echo MEASURE glob{i}\ntime ls -1 /tmp/completion/n1000/{pat} >/tmp/glob{i}\necho rc=$?\n'
 script+='mkdir /tmp/hfs-live; echo original >/tmp/hfs-live/before; ls -1 /tmp/hfs-live >/tmp/live-before; mv /tmp/hfs-live/before /tmp/hfs-live/after; ls -1 /tmp/hfs-live >/tmp/live-after; cat /tmp/hfs-live/a* >/tmp/live-glob; echo other >/mnt/CatalogBench/after; cat /tmp/hfs-live/after /mnt/CatalogBench/after >/tmp/volumes\n'
 script+="echo slash >'/tmp/hfs-live/%2F'; echo percent >'/tmp/hfs-live/%25'; echo literal >'/tmp/hfs-live/%252E'; mkdir /tmp/hfs-live/%2E; echo dots >/tmp/hfs-live/%2E/%2E%2E; cat '/tmp/hfs-live/%2F' '/tmp/hfs-live/%25' '/tmp/hfs-live/%252E' /tmp/hfs-live/%2E/%2E%2E >/tmp/unusual; find /tmp/hfs-live >/tmp/live-find; ls -la /tmp/hfs-live >/tmp/live-long; echo live-status:$?\nstatus runtime\n"
(d/'script').write_text('echo HFS-BEGIN\n'+script+f'echo FINISHED-{label}\n');(d/'profile').write_text('export PATH=/bin:/usr/bin\nsh /tmp/hfs-check >/tmp/hfs-results 2>&1\n')
steps=[f'hcopy -m /src/work/{build}/Clarice.bin :Clarice',f'hcopy -r {loc}/script "{data}tmp:hfs-check"',f'hcopy -r {loc}/profile "{data}etc:profile"']
for cmd,image in [('ls','core'),('find','inspect'),('du','inspect')]:steps.append(f'hcopy -r /src/work/{tools}/{image}.clx "{data}bin:{cmd}"')
hfs(d/'system.hda',steps)
sys.argv=['events',label];c=runpy.run_path('tests/terminal-phase2/events.py');send,chord,shot,g=[c[k] for k in ('send','chord','shot','g')]
try:
 time.sleep(6);send('speed video');send('click 472 52 2');time.sleep(1);shot('root');send('click 409 226 2');time.sleep(.5);send('click 237 198 1');chord(55,31);send('speed fast')
 deadline=time.monotonic()+480
 while not re.search(rb'(?m)^FINISHED-'+label.encode()+rb'\n',(d/'system.hda').read_bytes()):
  if time.monotonic()>deadline:shot('timeout');raise RuntimeError('HFS guest timeout')
  if g.poll() is not None:raise RuntimeError('guest stopped')
  if (d/'request-frame').exists():shot('running');(d/'request-frame').unlink()
  if (d/'request-input').exists():
   for request in (d/'request-input').read_text().splitlines():send(request)
   (d/'request-input').unlink()
  time.sleep(.5)
 send('speed video');shot('complete');chord(55,12);time.sleep(2)
finally:
 if g.poll() is None:send('quit');g.wait(timeout=8)
names=['hfs-results','hfs-diagnostic'] if kind=='diag' else ['hfs-results','live-before','live-after','live-glob','volumes','unusual','live-find','live-long']+[cmd.replace(' ','_')+'-'+str(n) for n in (10,1000) for cmd in ('ls -1','ls -lah','find','du -a','du -s')]+['glob'+str(i) for i in range(4)]
ev=out/label;ev.mkdir()
hfs(d/'system.hda',[f'hcopy -r "{data}tmp:{n}" /src/{ev.relative_to(root)}/{n}' for n in names])
if kind=='diag':
 s=(ev/'hfs-diagnostic').read_text()
 rows=re.findall(r'^complete run=(\d+) entries=(\d+).*? retained=(-?\d+)',s,re.M)
 assert len(rows)==12 and all(int(retained)==0 for run,n,retained in rows if int(run)>0),s
 # Keep first-run heap deltas visible; compare them against the baseline, rather
 # than calling one-time native UI setup a retained command allocation.
 events=re.findall(r'^input mode=\d correct=1 .*?heap_before=(\d+) heap_after=(\d+)',s,re.M)
 assert len(events)==3 and all(a==b for a,b in events),s
else:
 s=(ev/'hfs-results').read_text();assert s.count('remaining=0')==31 and s.count('rc=0')==39 and s.count('rc=1')==3,s
 for n,b in [('live-before',b'before\n'),('live-after',b'after\n'),('live-glob',b'original\n'),('volumes',b'original\nother\n'),('unusual',b'slash\npercent\nliteral\ndots\n')]:assert (ev/n).read_bytes()==b,(n,(ev/n).read_bytes())
 assert 'live-status:0\n' in s
print('PASS',kind,label)
