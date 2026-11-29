from pathlib import Path
import json,shutil,runpy,hashlib,subprocess,random
r=Path.cwd();b=r.parent/'Clarice-Main-SelfUpdate-Merge';d=r/'work/telnet-lifecycle/snow-integration';d.mkdir(parents=True,exist_ok=False);o=r/'outputs/telnet-integration'
s=json.loads((r/'work/telnet-integration/baseline-seal.json').read_text());images=r/'work/build'
for source,target in [('system.hda','system.hda'),('other.hda','other.hda')]:subprocess.run(['cp','-c',str(b/'work/hfs-1985-network'/source),str(d/target)],check=True)
for n in ['profile','config','secret']:shutil.copyfile(b/'work/hfs-1985-network'/n,d/n)
for n in ['config','secret']:(d/n).chmod(0o600)
rows=[]
for row in s['commands']:
 row=dict(row);p=images/(row['image']+'.clx');digest=hashlib.sha256(p.read_bytes()).hexdigest()
 if row['name']!='telnet':assert digest==row['sha256'],row['name']
 row.update(sha256=digest,bytes=p.stat().st_size);rows.append(row)
assert len(rows)==50
loader=runpy.run_path('scripts/release.py');loader['verify_commands'](r,[images/(x+'.clx') for x in sorted({q['image'] for q in rows})]+[r/'work/remote-sessions/telnetd.clx'])
assert hashlib.sha256((images/'Clarice.bin').read_bytes()).hexdigest()==s['core']['sha256']
accepted=json.loads((r/'outputs/telnet-lifecycle/identities.json').read_text())['candidate']
for path,key in [(r/'work/telnet/telnet.clx','telnet-fixed'),(r/'work/remote-sessions/telnetd.clx','telnetd-reconnect')]:assert hashlib.sha256(path.read_bytes()).hexdigest()==accepted[key]['sha256']
(r/'work/telnet-integration/qualification.json').write_text(json.dumps(dict(qualification_only=True,core=s['core'],build=s['build'],commands=rows,source_commit='c1da829b0c02cfb92be7cf152c93c61283d41dc8'),indent=2)+'\n')
rng=random.Random(1985);(d/'sort64').write_bytes(b''.join(f'{rng.randrange(10000):07}\n'.encode() for _ in range(8192)))
(d/'expected-sort').write_bytes(b''.join(sorted((d/'sort64').read_bytes().splitlines(keepends=True))))
script='echo COMBINED-BEGIN\nnetheap2\n'
script+='for name in '+' '.join(x['name'] for x in rows)+'; do appinstall check /bin/$name; echo CHECK-$name:$?; done\n'
script+='''printf 'a a\\n' | sed 's/a/b/g' >/tmp/it-literal
printf 'aa12zz\\n' | sed 's/[0-9][0-9]*/X/' >/tmp/it-regex
printf 'a b\\n' | cat | tr a-z A-Z >/tmp/it-pipeline
sh -c 'f() { printf "<%s>\\n" "$1"; }; f "a b"' >/tmp/it-quoted
printf 'start\\n' >/tmp/it-appends
for i in 1 2 3 4 5; do printf 'end\\n' >>/tmp/it-appends; done
mkdir /tmp/it-hfs
printf 'live\\n' >/tmp/it-hfs/before
mv /tmp/it-hfs/before /tmp/it-hfs/after
cat /tmp/it-hfs/a* >/tmp/it-live
for trial in 1 2 3; do
 time sort -n /tmp/it-sort64 >/tmp/it-sorted
 echo SORT-$trial:$?
 status runtime
 done
netheap2
false
echo FALSE:$?
ls --invalid-it-option >/tmp/it-error 2>&1
echo INVALID:$?
status runtime
echo COMBINED-DONE
'''
(d/'combined').write_text(script)
hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs'];base=':System Folder:Clarice Data:';loc='/src/work/telnet-lifecycle/snow-integration'
steps=[f'hcopy -m /src/work/build/Clarice.bin :Clarice']+[f'hcopy -r /src/work/build/{row["image"]}.clx "{base}bin:{row["name"]}"' for row in rows]+[f'hcopy -r /src/work/remote-sessions/telnetd.clx "{base}bin:telnetd"',f'hcopy -r {loc}/profile "{base}etc:profile"',f'hcopy -r {loc}/config "{base}etc:clarice:telnet.conf"',f'hcopy -r {loc}/combined "{base}tmp:it-combined"',f'hcopy -r {loc}/sort64 "{base}tmp:it-sort64"']
hfs(d/'system.hda',steps)
print('PASS 50 managed images plus sidecar validated; unchanged Core and49 images; rebuilt Telnet pair byte-identical to SE-qualified candidate')
