from pathlib import Path
import sys,json,hashlib,tarfile,zipfile,struct,binascii,subprocess
r=Path.cwd();sys.path.insert(0,str(r/'scripts'));import release,repository
sha=lambda data:hashlib.sha256(data).hexdigest()
base=r/'work/rollup-1984/distribution';seal=release.verified(r)
index,rows=repository.verified_repository(base/'repository')
assert seal['build']==2026111984 and len(rows)==51 and len(seal['commands'])==50
assert 'less' not in {c['name'] for c in seal['commands']}
assert '#define CLX_RUNTIME_MINOR 11' in (r/'src/module.inc').read_text()
kit=base/'kit';stem='Clarice-0.5.1-2026111984'
with zipfile.ZipFile(kit/(stem+'-Installer.zip')) as z:
 assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))
 files={n.removeprefix('Clarice 0.5.1/'):z.read(n) for n in z.namelist()}
p=json.loads(files.pop('Package.json'));assert p['files']=={k:sha(v) for k,v in files.items()}
assert p['build']==seal['build'] and p['seal_identity']==seal['identity']
assert p['product_commit']==subprocess.check_output(['git','rev-parse','110dc2a'],text=True).strip()
source=kit/p['source_archive'];assert sha(source.read_bytes())==p['source_sha256']
with tarfile.open(source) as t:
 manifest=json.load(t.extractfile('SOURCE-MANIFEST.json'));actual={}
 for m in t:
  if m.isfile() and m.name!='SOURCE-MANIFEST.json':
   h=hashlib.sha256();f=t.extractfile(m)
   for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
   assert m.name not in actual;actual[m.name]=h.hexdigest()
 assert actual==manifest['files']
 assert manifest['binary_seal_identity']==seal['identity']
 expected={n:files[n] for n in ('Release','Clarice.bin')}
 expected.update({n:v for n,v in files.items() if n.startswith('Utilities/')})
 with tarfile.open(r/'work/distribution/Clarice-release.tar') as bundle:
  got={m.name:bundle.extractfile(m).read() for m in bundle if m.isfile()}
  assert got==expected
for c in seal['commands']:assert sha(files['Utilities/'+c['name']])==c['sha256']
wrapped=(base/'native-kit/Clarice-1984-Installer.sit.bin').read_bytes()
assert binascii.crc_hqx(wrapped[:124],0)==int.from_bytes(wrapped[124:126],'big')
assert wrapped[65:73]==b'SIT!SITx'
assert wrapped[128:128+int.from_bytes(wrapped[83:87],'big')]==(base/'native-kit/Clarice-1984-Installer.sit').read_bytes()
ex=base/'extracted/Clarice 1984 Installer';native=json.loads((ex/'Package.json').read_bytes())
assert native['source_zip_sha256']==sha((kit/(stem+'-Installer.zip')).read_bytes())
assert native['source_sha256']==p['source_sha256']
for name,digest in native['files'].items():assert sha((ex/name).read_bytes())==digest,name
for name,record in native['native_applications'].items():
 b=files[name+'.bin'];dl,rl=struct.unpack_from('>II',b,83);off=128+(dl+127)//128*128
 assert ((ex/name).read_bytes() if (ex/name).exists() else b'')==b[128:128+dl]
 ad=(ex/(name+'.rsrc')).read_bytes();assert int.from_bytes(ad[:4],'big')==0x00051607
 entries={}
 for i in range(int.from_bytes(ad[24:26],'big')):
  kind,pos,n=struct.unpack_from('>III',ad,26+i*12);entries[kind]=ad[pos:pos+n]
 assert entries[2]==b[off:off+rl] and entries[9][:8]==b[65:73]
 assert sha(entries[2])==record['resource_sha256']
for folder in (kit,base/'native-kit'):
 for line in (folder/'SHA256SUMS.txt').read_text().splitlines():
  digest,name=line.split('  ');assert sha((folder/name).read_bytes())==digest
before=json.loads((r/'work/rollup-1984/preservation.json').read_text())
count=0
for dest,record in before['roots'].items():
 d=Path(dest);assert sha((d/'index.txt').read_bytes())==record['index_sha256']
 for name,metadata in record['files'].items():
  prior_file=d/name;assert prior_file.is_file() and {'bytes':prior_file.stat().st_size,'mtime_ns':prior_file.stat().st_mtime_ns}==metadata,name
  count+=1
assert subprocess.check_output(['git','show-ref','--tags'],text=True)==before['tags']
for ref,commit in before['experiment_refs'].items():assert subprocess.check_output(['git','rev-parse',ref],text=True).strip()==commit
report=dict(build=seal['build'],product=p['product_commit'],entries=len(rows),payloads=len({leaf for _,leaf,_ in rows}),tools=len(seal['commands']),source_files=len(actual),native_forks_and_finder=True,zip_source_tar_and_sit_verified=True,protected_assets_preserved=count,published=False,physical_hardware=False,artifacts={str(f.relative_to(r)):{'bytes':f.stat().st_size,'sha256':sha(f.read_bytes())} for f in [kit/(stem+'-Installer.zip'),source,base/'native-kit/Clarice-1984-Installer.sit.bin',r/'work/distribution/Clarice-release.tar']})
(r/'outputs/performance-rollup-1984/verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
