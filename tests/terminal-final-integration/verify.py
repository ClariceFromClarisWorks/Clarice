"""Check integrated binary equivalence and the unchanged standard CLX collection."""
from pathlib import Path
import hashlib,json,re,struct,subprocess
root=Path.cwd();out=root/'outputs/terminal-final-integration';candidate=root.parent/'Clarice-Terminal-Phase2'
ns={};exec((root/'tests/terminal-phase2/size.py').read_text().split('result={};objects={}')[0],ns)
resources=ns['resources'];result={'build':2026111979,'product_commit':subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),'binaries':{}}
for kind,old in [('normal','resize-final-normal'),('bench','resize-final-bench'),('events','resize-final-events')]:
 p=root/'work'/('integrated-'+kind)/'Clarice.bin';b,fork,r=resources(p);ob,of,orr=resources(candidate/'work'/old/'Clarice.bin')
 assert r==orr and fork==of and b[128:]==ob[128:],kind
 result['binaries'][kind]={'sha256':hashlib.sha256(b).hexdigest(),'bytes':len(b),'resource_bytes':len(fork),'resource_sha256':hashlib.sha256(fork).hexdigest(),'CODE1_bytes':len(r['CODE:1']),'CODE1_sha256':hashlib.sha256(r['CODE:1']).hexdigest(),'SIZE':r['SIZE:-1'].hex(),'accepted_resource_equivalent':True}
assert subprocess.check_output(['git','diff','2c2bcad','--','src','scripts','tests/te32k','tests/terminal']).decode()==''
allowed={'src/CMakeLists.txt','src/app.c','src/direct-view.inc','src/prepared-scroll.inc','src/reflow.c'}
assert set(subprocess.check_output(['git','diff','--name-only','f02cbfe','HEAD','--','src'],text=True).splitlines())==allowed
pub=root.parent/'Clarice-Main-SelfUpdate-Merge/work/vi-standard-1979/repository'
entries=[s.split('\t') for s in (pub/'index.txt').read_text().splitlines()[1:] if s.startswith('tool\t')]
std=dict(re.findall(r'CLARICE_COMMAND\("([^"]+)", "([^"]+)"\)',(root/'src/standard-commands.inc').read_text()))
assert len(entries)==len(std)==50 and {e[1] for e in entries}==set(std)
known={x['name']:x for x in json.loads((pub.parent/'tree/work/distribution/kit/manifest.json').read_text())}
exports=set(re.findall(r'CLX_IMPORT\("([^"]+)"',(root/'src/clx-imports.inc').read_text()))-{'app_nano_mark','app_nano_refresh'}
def fnv(data):
 h=2166136261
 for x in data:h=((h^x)*16777619)&0xffffffff
 return h
result['utilities']=[]
for e in entries:
 b=(pub/e[5]).read_bytes();assert len(b)==int(e[3]) and hashlib.sha256(b).hexdigest()==known[e[1]]['sha256']
 magic,version,size,entry,nr,ni,checksum,reserved=struct.unpack_from('>4s7I',b);hs=48 if version==2 else 32
 assert magic==b'CLX1' and version in (1,2) and not reserved and entry<size and entry%2==0 and len(b)==hs+size+12*nr+64*ni and fnv(b[hs:])==checksum
 if version==2:
  major,minor,caps,headerhash=struct.unpack_from('>4I',b,32);assert major==1 and minor<=11 and caps&~1==0 and fnv(b[:44])==headerhash
 names=[b[hs+size+12*nr+i*64:hs+size+12*nr+(i+1)*64].split(b'\0',1)[0].decode() for i in range(ni)]
 assert set(names)<=exports,(e[1],set(names)-exports)
 result['utilities'].append({'name':e[1],'payload':e[5],'sha256':hashlib.sha256(b).hexdigest(),'imports':ni,'format':version})
(out/'verification.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS identical accepted application resources in all three builds; unchanged loader/interfaces; 50 standard utility identities, CLX checksums and import compatibility')
