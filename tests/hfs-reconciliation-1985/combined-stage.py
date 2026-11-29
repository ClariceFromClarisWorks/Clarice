"""Stage accepted development bytes under versioned paths; preserve active indexes."""
from pathlib import Path
import sys,json,hashlib,urllib.request,tarfile,os,tempfile,zipfile
sys.path.insert(0,'scripts');import repository,release
r=Path.cwd();base=r/'work/hfs-reconciliation-1985/distribution';src=base/'repository';kit=base/'kit';sha=lambda b:hashlib.sha256(b).hexdigest()
http=r/'work/publication/http/full/stage-1985';afp=Path('/Volumes/Private/Macintosh Exchange/Clarice/stage-1985')
assert Path('/Volumes/Private').is_mount()
index,rows=repository.verified_repository(src);assert len(rows)==51
with zipfile.ZipFile(next(kit.glob('*Installer.zip'))) as z:product=json.loads(z.read('Clarice 0.5.1/Package.json'))['product_commit']
files={leaf:b for _,leaf,b in rows}
files.update({'index.txt':index,'Source-1985.tar.gz':next(kit.glob('*Source.tar.gz')).read_bytes(),'Clarice-1985-Installer.zip':next(kit.glob('*Installer.zip')).read_bytes(),'Clarice-1985-Installer.sit.bin':next((base/'native-kit').glob('*.sit.bin')).read_bytes(),'Clarice-1985.tar':(r/'work/distribution/Clarice-release.tar').read_bytes(),'seal-2026111985.json':(r/'work/release/sealed.json').read_bytes()})
files['Telnetd-1985.clx']=(r/'work/remote-sessions/telnetd.clx').read_bytes()
files['Build-1985.txt']=(f'Clarice development build 2026111985, product {product}\nVerified hardware candidate; active updater index unchanged.\n'+''.join(sha(b)+'  '+n+'\n' for n,b in sorted(files.items()))).encode()
manifest={n:{'bytes':len(b),'sha256':sha(b)} for n,b in sorted(files.items())}
files['Manifest-1985.json']=(json.dumps(manifest,indent=2)+'\n').encode()
for dest in (http,afp):
 dest.mkdir(parents=True,exist_ok=True)
 for n,b in files.items():
  p=dest/n
  if dest==afp and len(b)>1048576 and not p.exists():
   fd,temporary=tempfile.mkstemp(prefix='.pub-',dir=dest)
   try:
    with os.fdopen(fd,'wb') as f:
     for i in range(0,len(b),65536):f.write(b[i:i+65536])
     f.flush();os.fsync(f.fileno())
    assert Path(temporary).read_bytes()==b,n
    Path(temporary).replace(p)
   finally:Path(temporary).unlink(missing_ok=True)
  repository.immutable(p,b)
 assert repository.verified_repository(dest)[0]==index
url='http://192.168.1.112:8089/full/stage-1985/'
for n,b in files.items():
 assert (http/n).read_bytes()==(afp/n).read_bytes()==b,n
 with urllib.request.urlopen(url+n,timeout=90) as response:assert response.read()==b,n
report={'build':2026111985,'product':product,'entries':len(rows),'distinct_payloads':len({leaf for _,leaf,_ in rows}),'manifest_sha256':sha(files['Manifest-1985.json']),'files':manifest,'http':url,'afp':str(afp),'active_index_changed':False,'published_release':False}
(r/'outputs/hfs-reconciliation-1985/staging.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS byte-identical staged HTTP/AFP manifest,51 entries and every payload/archive via HTTP readback')
