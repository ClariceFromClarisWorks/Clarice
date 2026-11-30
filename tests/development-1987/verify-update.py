from pathlib import Path
import runpy,json,struct,hashlib,sys
r=Path.cwd();d=r/'work/development-1987/update-snow';out=r/'outputs/development-1987/update-snow'
sys.path.insert(0,str(r/'scripts'));import release,repository
seal=release.verified(r);index,rows=repository.verified_repository(r/'work/development-1987/repository-local')
assert (out/'dev87-checkrc').read_text()=='0\n'
assert (out/'dev87-sed').read_bytes()==b'alpha Z\n'
assert (out/'dev87-wc').read_text().split()==['1','2']
for name in ('wc','tr'):
 text=(out/('dev87-'+name+'-help')).read_text();assert text and name in text and max(map(len,text.splitlines()))<=80
assert 'remaining=0' in (out/'dev87-runtime').read_text()
checks=__import__('re').findall(r'CHECK-([^:]+):([0-9]+)',(out/'dev87-tools').read_text());assert len(checks)==50 and all(v=='0' for _,v in checks)
for x in seal['commands']:assert hashlib.sha256((d/x['name']).read_bytes()).hexdigest()==x['sha256'],x['name']
def forks(b):
 dl,rl=struct.unpack_from('>II',b,83);off=128+(dl+127)//128*128;rs=b[off:off+rl];return b[65:73],b[128:128+dl],rs[:16]+rs[128:]
assert forks((d/'Clarice.bin').read_bytes())==forks((r/'work/build/Clarice.bin').read_bytes())
expected=['CLARICE-INSTALLED 1']+['\t'.join(row.split('\t')[:5]) for row,_,_ in rows]
catalog=(d/'installed.catalog').read_text().splitlines();assert catalog[0]==expected[0]
# The production journal is append-only. Last complete record wins.
latest={}
for row in catalog[1:]:latest[tuple(row.split('\t')[:2])]=row
assert set(latest.values())==set(expected[1:])
assert any('2026111982' in row for row in catalog[1:]),'older journal history was discarded'
report={'build':seal['build'],'route':'mounted-volume native updater and automatic helper/relaunch','source':'Verified1986 installed base, private Perf repository','core_forks_and_finder':True,'managed_tools_exact':50,'catalog_exact':True,'post_relaunch_check':0,'command_ownership_remaining':0,'serial_used':False,'physical_hardware':False}
(out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS native mounted update, Core/50tools/catalog exact, automatic relaunch and post-check0, sed output and ownership0')
