from pathlib import Path
import json,re,statistics,csv,hashlib,subprocess
r=Path.cwd();out=r/'outputs/command-startup';result={}
for label in ('startup-before2','startup-after'):
 rows=list(csv.DictReader((out/(label+'.csv')).read_text().split('STARTUP DONE')[0].splitlines()))
 assert len(rows)==42 and all(x['status']=='0' and x['remaining']=='0' for x in rows)
 result[label]={}
 for case in dict.fromkeys(x['case'] for x in rows):
  samples=[x for x in rows if x['case']==case];result[label][case]={'first':samples[0],'warm':{k:{'median':statistics.median(int(x[k]) for x in samples[1:]),'range':[min(int(x[k]) for x in samples[1:]),max(int(x[k]) for x in samples[1:])]} for k in samples[0] if k not in ('case','run')}}
for label in ('startup-normal-before2','startup-normal-after'):
 s=(out/(label+'.csv')).read_text();assert all(t in s for t in ('base=0','pipe=0','missing=1','invalid=2','STARTUP DONE'))
 assert not re.search(r'remaining=[1-9]',s)
 result[label]={}
 for part in s.split('CASE ')[1:]:
  name=part.splitlines()[0];times=re.findall(r'real (\d+)\.(\d+) s',part)
  # time truncates to hundredths; map back to the unique 60 Hz tick count.
  ticks=[next(t for t in range(int(a)*60,(int(a)+1)*60) if (t%60)*100//60==int(b)) for a,b in times]
  assert len(ticks)==4
  result[label][name]={'first_ticks':ticks[0],'ten_command_batches':ticks[1:],'median':statistics.median(ticks[1:])}
(out/'measurements.json').write_text(json.dumps(result,indent=2)+'\n')
for case,x in result['startup-normal-before2'].items():
 y=result['startup-normal-after'][case];print(case,x['first_ticks'],y['first_ticks'],x['ten_command_batches'],y['ten_command_batches'])
print('PASS phase samples, normal output/status, zero retained invocation ownership')
