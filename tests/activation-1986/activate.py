"""Activate the verified development index only; retain immutable recovery files."""
from pathlib import Path
import sys,json,hashlib,subprocess,urllib.request
sys.path.insert(0,'scripts');import repository
r=Path.cwd();out=r/'outputs/activation-1986';sha=lambda b:hashlib.sha256(b).hexdigest()
http=r/'work/publication/http/full';afp=Path('/Volumes/Private/Macintosh Exchange/Clarice');src=http/'stage-1986';assert Path('/Volumes/Private').is_mount()
accepted=json.loads((r/'outputs/development-1986/staging.json').read_text())
manifest=(src/'Manifest-1986.json').read_bytes()
assert sha(manifest)==accepted['files']['Manifest-1986.json']['sha256']
files=json.loads(manifest)
index,rows=repository.verified_repository(src)
assert sha(index)==accepted['files']['index.txt']['sha256']
assert len(rows)==accepted['entries']==51 and all(row.split('\t')[2]=='2026111986' for row,_,_ in rows)
assert (afp/'stage-1986/index.txt').read_bytes()==index
for _,leaf,b in rows:
 assert sha(b)==files[leaf]['sha256']
 assert (afp/'stage-1986'/leaf).read_bytes()==b
before={'origin_main':subprocess.check_output(['git','rev-parse','origin/main'],text=True).strip(),'tags':subprocess.check_output(['git','show-ref','--tags'],text=True),'destinations':{}}
for dest in (http,afp):
 old,prior=repository.verified_repository(dest);assert {row.split('\t')[2] for row,_,_ in prior}=={'2026111983'} and sha(old)==next(iter(accepted['active_index_sha256'].values()))
 entries={str(p.relative_to(dest)):{'bytes':p.stat().st_size,'mtime_ns':p.stat().st_mtime_ns} for p in dest.rglob('*') if p.is_file()}
 before['destinations'][str(dest)]={'index_sha256':sha(old),'archive':'idx-'+sha(old)[:20]+'.txt','files':entries}
 (out/('http-before-index.txt' if dest==http else 'afp-before-index.txt')).write_bytes(old)
(out/'before.json').write_text(json.dumps(before,indent=2)+'\n')
# Prestage the exact immutable payloads in BOTH destinations before activation.
for dest in (http,afp):
 old=(dest/'index.txt').read_bytes();repository.immutable(dest/('idx-'+sha(old)[:20]+'.txt'),old)
 for _,leaf,b in rows:repository.immutable(dest/leaf,b)
 repository.immutable(dest/('idx-'+sha(index)[:20]+'.txt'),index)
# Established atomic mirror: AFP first, HTTP second, active index always last.
for dest in (afp,http):
 assert sha((dest/'index.txt').read_bytes())==next(iter(accepted['active_index_sha256'].values()))
 repository.mirror(src,dest)
for dest in (http,afp):
 assert repository.verified_repository(dest)[0]==index
 record=before['destinations'][str(dest)]
 assert sha((dest/record['archive']).read_bytes())==record['index_sha256']
 for leaf,metadata in record['files'].items():
  if leaf=='index.txt':continue
  p=dest/leaf;assert p.is_file() and {'bytes':p.stat().st_size,'mtime_ns':p.stat().st_mtime_ns}==metadata,leaf
url='http://192.168.1.112:8089/full/'
def get(name):
 with urllib.request.urlopen(url+name,timeout=60) as f:return f.read()
assert get('index.txt')==index
archive=before['destinations'][str(http)]['archive']
assert sha(get(archive))==next(iter(accepted['active_index_sha256'].values()))
for _,leaf,data in prior:assert get(leaf)==data==(afp/leaf).read_bytes()
for leaf,b in {leaf:b for _,leaf,b in rows}.items():assert get(leaf)==b==(afp/leaf).read_bytes()
assert subprocess.check_output(['git','show-ref','--tags'],text=True)==before['tags']
result={'build':2026111986,'product':accepted['product'],'index_sha256':sha(index),'entries':51,'distinct_payloads':len({leaf for _,leaf,_ in rows}),'HTTP_index_and_all_payloads_read_back':True,'AFP_index_and_all_payloads_read_back':True,'old_indexes_archived':{dest:rec['archive'] for dest,rec in before['destinations'].items()},'prior_files_preserved':{dest:len(rec['files'])-1 for dest,rec in before['destinations'].items()},'tags_unchanged':True,'github_push':False,'release_published':False,'physical_hardware_accessed':False}
assert subprocess.check_output(['git','rev-parse','origin/main'],text=True).strip()==before['origin_main']
(out/'verification.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
