"""Packaging-only HFS roundtrip in stopped disposable acceptance image."""
from pathlib import Path
import runpy,json,hashlib,struct
root=Path.cwd();disk=root/'work/terminal-phase2/combined-1985-utilities/system.hda';out=root/'work/hfs-reconciliation-1985/kit-readback';out.mkdir(parents=True,exist_ok=False)
release=runpy.run_path('scripts/release.py')['verified'](root);hfs=runpy.run_path('tests/terminal-phase2/media.py')['hfs']
apps=[('work/build/Clarice.bin','Clarice','Clarice.bin'),('work/install-ux/build/Clarice.bin','Install Clarice','Install.bin'),('work/update-helper/ClariceUpdater.bin','Recover Clarice','Recover.bin')]
commands=[f'hcopy -m /src/{src} ":{name}"' for src,name,_ in apps]
commands+=['hcopy -r /src/work/distribution/kit/Release :Release']
commands+=[f'hcopy -m ":{name}" /src/work/hfs-reconciliation-1985/kit-readback/{dest}' for _,name,dest in apps]
commands+=['hcopy -r :Release /src/work/hfs-reconciliation-1985/kit-readback/Release']
commands += [f'hcopy -r ":System Folder:Clarice Data:tmp:combined-tools:{r["name"]}" /src/work/hfs-reconciliation-1985/kit-readback/{r["name"]}' for r in release['commands']]
hfs(disk,commands)
def forks(b):
 d,r=struct.unpack_from('>II',b,83);start=128+((d+127)//128)*128
 return b[128:128+d],b[start:start+r]
records=[]
for src,name,dest in apps:
 a=(root/src).read_bytes();b=(out/dest).read_bytes();assert forks(a)==forks(b),(src,'fork difference')
 assert a[65:73]==b[65:73],(src,'type/creator difference')
 assert b[2:2+b[1]].decode('mac_roman')==name
 records.append(dict(name=name,file=dest,bytes=len(b),sha256=hashlib.sha256(b).hexdigest(),source_sha256=hashlib.sha256(a).hexdigest(),data_resource_forks_exact=True,type_creator=b[65:73].decode('mac_roman'),finder_flags_before=a[73:75].hex(),finder_flags_after=b[73:75].hex()))
assert (out/'Release').read_bytes()==(root/'work/distribution/kit/Release').read_bytes()
for r in release['commands']:assert hashlib.sha256((out/r['name']).read_bytes()).hexdigest()==r['sha256'],r['name']
result=dict(build=release['build'],sealed_identity=release['identity'],apps=records,commands_verified=len(release['commands']),release_sha256=hashlib.sha256((out/'Release').read_bytes()).hexdigest(),scope='Packaging roundtrip only; installer/recovery helper not executed')
(root/'outputs/hfs-reconciliation-1985/kit-roundtrip.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS native HFS roundtrip:3 APPLs exact forks/type/creator, Release exact,50 tools match seal; no installer execution')
