"""Stage only qualified1986 bytes in versioned HTTP/AFP directories; no activation."""
from pathlib import Path
import sys,json,hashlib,urllib.request,os,tempfile,subprocess
r=Path.cwd();main=r.parent/'Clarice-Main-SelfUpdate-Merge';sys.path.insert(0,str(r/'scripts'));import repository,release
base=r/'work/development-1986/distribution';src=base/'repository';evidence=r/'outputs/development-1986';work=r/'work/development-1986'
http_root=main/'work/publication/http/full';afp_root=Path('/Volumes/Private/Macintosh Exchange/Clarice')
http=http_root/'stage-1986';afp=afp_root/'stage-1986';url='http://192.168.1.112:8089/full/stage-1986/'
assert Path('/Volumes/Private').is_mount();assert http_root.is_dir() and afp_root.is_dir()
def sha(b):return hashlib.sha256(b).hexdigest()
def record(p):
 h=hashlib.sha256();n=0
 with p.open('rb') as f:
  for block in iter(lambda:f.read(1048576),b''):h.update(block);n+=len(block)
 return {'bytes':n,'sha256':h.hexdigest()}
def metadata(p):
 s=p.stat();return {'bytes':s.st_size,'mtime_ns':s.st_mtime_ns}
# The established host Python is3.9: use relative_to instead of newer Path API.
def within(p,parent):
 try:p.relative_to(parent);return True
 except ValueError:return False
# Keep snapshot traversal independent of files added within this stage.
def snapshot():
 local={str(p):{**metadata(p),**record(p)} for p in http_root.rglob('*') if p.is_file() and not within(p,http)}
 for p in [main/'outputs/namespace/build.log',main/'work/release/sealed.json']:local[str(p)]={**metadata(p),**record(p)}
 remote={str(p):metadata(p) for p in afp_root.rglob('*') if p.is_file() and not within(p,afp)}
 refs={ref:subprocess.check_output(['git','rev-parse',ref],cwd=main,text=True).strip() for ref in ['main','origin/main','v0.5.0','v0.5.1']}
 return {'local':local,'afp_metadata':remote,'refs':refs}
seal=release.verified(r);assert seal['build']==2026111986
accepted=json.loads((evidence/'verification.json').read_text());product=accepted['product'];assert product=='137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832'
for name,expected in accepted['artifacts'].items():assert record(r/name)==expected,name
index,rows=repository.verified_repository(src);assert len(rows)==51 and len(seal['commands'])==50
files={leaf:data for _,leaf,data in rows}
files.update({'index.txt':index,'Source-1986.tar.gz':base/'kit/Clarice-0.5.1-2026111986-Source.tar.gz','Clarice-1986-Installer.zip':base/'kit/Clarice-0.5.1-2026111986-Installer.zip','Clarice-1986-Installer.sit.bin':base/'native-kit/Clarice-1986-Installer.sit.bin','Clarice-1986.tar':base/'Clarice-1986.tar','seal-2026111986.json':base/'seal-2026111986.json','Telnetd-1986.clx':base/'optional/Telnetd-1986.clx'})
manifest={name:(record(value) if isinstance(value,Path) else {'bytes':len(value),'sha256':sha(value)}) for name,value in files.items()}
files['Build-1986.txt']=(f'Clarice development build2026111986\nProduct {product}\nBinary seal {seal["identity"]}\nVersioned development staging only; active updater unchanged. Exact consolidated build not deployed to physical SE.\nOptional Telnetd sidecar; no serial service or private configuration.\n'+''.join(v['sha256']+'  '+n+'\n' for n,v in sorted(manifest.items()))).encode()
manifest['Build-1986.txt']={'bytes':len(files['Build-1986.txt']),'sha256':sha(files['Build-1986.txt'])}
files['Manifest-1986.json']=(json.dumps(manifest,indent=2,sort_keys=True)+'\n').encode()
expected_all={**manifest,'Manifest-1986.json':{'bytes':len(files['Manifest-1986.json']),'sha256':sha(files['Manifest-1986.json'])}}
before=snapshot();(work/'staging-preservation.json').write_text(json.dumps(before,indent=2)+'\n');print('Protected existing files before staging',len(before['local']),len(before['afp_metadata']),flush=True)
active={str(p):p.read_bytes() for p in [http_root/'index.txt',afp_root/'index.txt']}
with urllib.request.urlopen('http://192.168.1.112:8089/full/index.txt',timeout=30) as response:assert response.read()==active[str(http_root/'index.txt')]
for destination in [http,afp]:
 destination.mkdir(exist_ok=True)
 assert not {p.name for p in destination.iterdir()}-set(files),'unexpected files in versioned stage'
 for name,value in files.items():
  p=destination/name;expected=expected_all[name]
  if p.exists():assert record(p)==expected,('immutable conflict',str(p));continue
  fd,temp=tempfile.mkstemp(prefix='.pub-',dir=destination)
  try:
   with os.fdopen(fd,'wb') as output:
    if isinstance(value,Path):
     with value.open('rb') as source:
      for chunk in iter(lambda:source.read(65536),b''):output.write(chunk)
    else:output.write(value)
    output.flush();os.fsync(output.fileno())
   assert record(Path(temp))==expected,('write/readback mismatch',name)
   Path(temp).replace(p)
  finally:Path(temp).unlink(missing_ok=True)
 assert repository.verified_repository(destination)[0]==index
 print('Staged and read back',destination,flush=True)
for name,expected in expected_all.items():
 assert record(http/name)==record(afp/name)==expected,name
 h=hashlib.sha256();n=0
 with urllib.request.urlopen(url+name,timeout=120) as response:
  assert response.status==200
  for block in iter(lambda:response.read(1048576),b''):h.update(block);n+=len(block)
 assert {'bytes':n,'sha256':h.hexdigest()}==expected,('HTTP readback',name)
print('Every staged byte verified through HTTP and AFP',flush=True)
assert snapshot()==before,'pre-existing files or protected refs changed'
for name,value in active.items():assert Path(name).read_bytes()==value
with urllib.request.urlopen('http://192.168.1.112:8089/full/index.txt',timeout=30) as response:assert response.read()==active[str(http_root/'index.txt')]
versions=sorted({int(line.split('\t')[2]) for line in active[str(http_root/'index.txt')].decode().splitlines()[1:]})
report={'build':2026111986,'product':product,'binary_seal':seal['identity'],'entries':len(rows),'distinct_payloads':len({leaf for _,leaf,_ in rows}),'staged_files':len(files),'files':expected_all,'http':url,'afp':str(afp),'native_installer_url':url+'Clarice-1986-Installer.sit.bin','active_updater_versions':versions,'active_index_sha256':{name:sha(value) for name,value in active.items()},'active_index_changed':False,'protected_local_files':len(before['local']),'protected_afp_files_metadata':len(before['afp_metadata']),'recovery_preserved':True,'github_pushed':False,'public_release':False,'physical_hardware':False}
(evidence/'staging.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS HTTP/AFP parity; active updater and recovery unchanged',flush=True)
