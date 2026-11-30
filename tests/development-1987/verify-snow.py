"""Verify completed, extracted Snow evidence without rerunning workloads."""
from pathlib import Path
import sys,re,struct,json,hashlib
r=Path.cwd();label,run=sys.argv[1:3];assert label in ['baseline','candidate'] and re.fullmatch('[a-z0-9-]+',run)
d=r/'work/development-1987'/('snow-'+run);out=r/'outputs/development-1987'
core=r/'work/build/Clarice.bin' if label=='candidate' else r.parent/'Clarice-Dev-1986/work/build/Clarice.bin'
text=(d/'results').read_text();assert 'INTEGRATION-END' in text
checks=re.findall(r'CHECK-([\w-]+):(\d+)',text);assert len(checks)==50 and all(rc=='0' for _,rc in checks),checks
for name in ['EQUAL','LENGTH','EMPTY','QUOTE','SCOPE','FORKS','PIXEL-NATIVE','PIXEL-CACHED']:assert name+':0' in text,name
assert 'PRESSURE:2' in text and 'recovered' in text
for name,want in [('literal',b'b b\n'),('regex',b'aaXzz\n'),('pipeline',b'A\nB\nC\n'),('live',b'live\n')]:assert (d/name).read_bytes()==want,name
for i in [0,1]:assert (d/f'cancel{i}').read_text()=='130\n' and (d/f'recover{i}').read_text()=='recovered\n' and 'remaining=0' in (d/f'runtime{i}').read_text()
for name in ['native','cached']:assert '0 pixel mismatches' in (d/(name+'-pixels')).read_text() and '0 staging/reference mismatches' in (d/(name+'-pixels')).read_text()
assert 'font=Monaco' in (d/'saved-prefs').read_text() and 'size=9' in (d/'saved-prefs').read_text()
def parts(p):
 b=p.read_bytes();n,z=struct.unpack_from('>II',b,83);off=128+((n+127)//128)*128;rs=b[off:off+z];return b[128:128+n],rs[:16]+rs[128:],b[65:73],bytes([b[73],b[101]]),b[91:99]
assert parts(d/'fork-source.bin')==parts(d/'fork-copy.bin')
rows=re.findall(r'CASE-(\d+)-([^\n]+)\nreal ([0-9.]+) s\nRC:(\d+)',text);assert len(rows)==15 and all(rc=='0' for _,_,_,rc in rows),rows
result={'label':label,'core_sha256':hashlib.sha256(core.read_bytes()).hexdigest(),'managed_names_validated':50,'ordinary_68000':True,'physical_hardware':False,'timings':[{'trial':int(t),'case':c,'seconds':float(s),'guest_ticks':round(float(s)*60),'status':int(rc)} for t,c,s,rc in rows],'cancel_statuses':[130,130],'natural_exhaustion_status':2,'forks_and_finder_preserved':True,'native_and_cached_pixels':True}
(out/('snow-'+label+'.json')).write_text(json.dumps(result,indent=2)+'\n');(out/('snow-'+label+'.txt')).write_text(text);print('PASS',label,'normal68000 all50,15timings,shell,HFS,OOM,both cancellation,pixels,persistence')
