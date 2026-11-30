"""Versioned local HTTP stage and offline AFP mirror; never activate root indexes."""
from pathlib import Path
import json,hashlib,shutil,subprocess,sys,urllib.request
r=Path.cwd();main=r.parent/'Clarice-Main-SelfUpdate-Merge';base=r/'work/development-1987/distribution'
sys.path.insert(0,str(r/'scripts'));import release,repository
seal=release.verified(r);index,rows=repository.verified_repository(base/'repository');assert seal['build']==2026111987 and len(rows)==51
http=main/'work/publication/http/full/stage-1987';afp=r/'work/development-1987/afp-staging'
active=main/'work/publication/http/full/index.txt';before=active.read_bytes();assert hashlib.sha256(before).hexdigest()=='77aa3d7018834f771f0fcd5f127f1c2e4dd4fc7fafccf6065d07b12706cfdacc'
kit=base/'kit';native=base/'native-kit'
files={leaf:base/'repository'/leaf for _,leaf,_ in rows};files['index.txt']=base/'repository/index.txt'
files.update({'Clarice-1987-Installer.zip':kit/'Clarice-0.6.0-2026111987-Installer.zip','Clarice-1987-Installer.sit.bin':native/'Clarice-1987-Installer.sit.bin','Source-1987.tar.gz':kit/'Clarice-0.6.0-2026111987-Source.tar.gz','Clarice-1987.tar':base/'Clarice-1987.tar','seal-2026111987.json':base/'seal-2026111987.json'})
(base/'Build-1987.txt').write_text('Clarice local development build2026111987\nProduct9dbfc47b1545e784f97fc892e3c3e3b179622f17\nPhysical gate explicitly waived by user30November2026; manual retrospective SE tests pending.\nHost and ordinary68000Snow qualified. No new release or updater activation.\nPublished v0.6.0/build1986 remains unchanged.\n')
files['Build-1987.txt']=base/'Build-1987.txt'
def record(p):return {'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()}
manifest={n:record(p) for n,p in files.items()};(base/'Manifest-1987.json').write_text(json.dumps(manifest,sort_keys=True,indent=2)+'\n');files['Manifest-1987.json']=base/'Manifest-1987.json'
(base/'SHA256SUMS-1987.txt').write_text(''.join(v['sha256']+'  '+n+'\n' for n,v in sorted(manifest.items())));files['SHA256SUMS-1987.txt']=base/'SHA256SUMS-1987.txt'
for dst in [http,afp]:
 dst.mkdir(parents=True,exist_ok=False)
 for n,p in files.items():subprocess.run(['cp','-c',str(p),str(dst/n)],check=True)
 assert repository.verified_repository(dst)[0]==index
for n,p in files.items():
 expected=record(p);assert record(http/n)==record(afp/n)==expected,n
 h=hashlib.sha256();length=0
 with urllib.request.urlopen('http://192.168.1.112:8089/full/stage-1987/'+n,timeout=120) as f:
  while True:
   block=f.read(1048576)
   if not block:break
   length+=len(block);h.update(block)
 assert {'bytes':length,'sha256':h.hexdigest()}==expected,n
assert active.read_bytes()==before
report={'build':seal['build'],'seal':seal['identity'],'product':'9dbfc47b1545e784f97fc892e3c3e3b179622f17','http_versioned_stage':str(http),'http_url':'http://192.168.1.112:8089/full/stage-1987/','offline_afp_mirror':str(afp),'live_afp_staged':False,'live_afp_reason':'Share unavailable; no credentials/configuration changed','http_and_offline_mirror_byte_parity':True,'entries':len(rows),'distinct_payloads':len({leaf for _,leaf,_ in rows}),'files':{n:record(p) for n,p in files.items()},'active_index_sha256':hashlib.sha256(before).hexdigest(),'canonical_activated':False,'github_pushed':False,'physical_deployed':False,'physical_gate':'User waived; manual retrospective SE acceptance pending'}
(r/'outputs/development-1987/staging.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS versioned HTTP stage and offline AFP mirror; full HTTP downloads verified; canonical index unchanged')
