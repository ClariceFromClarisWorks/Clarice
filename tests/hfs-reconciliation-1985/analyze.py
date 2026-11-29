"""Compare complete-operation guest time-command results and exact output."""
from pathlib import Path
import json,re,statistics,hashlib
out=Path('outputs/hfs-reconciliation-1985');result={}
for label,name in [('baseline','hfs-1985-before-normal3'),('candidate','hfs-1985-after-normal2')]:
 d=out/name;s=(d/'hfs-results').read_text();rows={}
 for name,seconds,status in re.findall(r'^MEASURE (.*)\n(?:ls:.*\n)?real ([\d.]+) s\nrc=(\d+)$',s,re.M):
  assert int(status)==(1 if name=='glob2' else 0),(name,status)
  # time prints hundredths from TickCount; rounding to ticks reverses that
  # display quantisation (at most0.3tick), without using host execution time.
  rows.setdefault(name,[]).append(round(float(seconds)*60))
 assert len(rows)==14 and all(len(v)==3 for v in rows.values()),rows
 result[label]={'guest_ticks':rows,'summary':{k:{'median':statistics.median(v),'range':[min(v),max(v)]} for k,v in rows.items()},'remaining_zero':s.count('remaining=0')}
 assert result[label]['remaining_zero']==31
for p in (out/'hfs-1985-before-normal3').iterdir():
 if p.name=='hfs-results':continue
 q=out/'hfs-1985-after-normal2'/p.name
 a,b=p.read_bytes(),q.read_bytes()
 if p.name=='live-long':
  a=re.sub(rb'\d{4}-\d\d-\d\d \d\d:\d\d',b'<creation-time>',a)
  b=re.sub(rb'\d{4}-\d\d-\d\d \d\d:\d\d',b'<creation-time>',b)
 assert a==b,p.name
result['timing_limit']='The direct globN time rows time ls after argument expansion; no expansion-speed claim uses them.'
result['output_correctness']='Every listing, traversal, glob, volume and unusual-name file is byte-identical; newly created live-long timestamps are normalised.'
for name in result['baseline']['summary']:
 a=result['baseline']['summary'][name];b=result['candidate']['summary'][name];print(name,a,'->',b)
(out/'normal-comparison.json').write_text(json.dumps(result,indent=2)+'\n')
