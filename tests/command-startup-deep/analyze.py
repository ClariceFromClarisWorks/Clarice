from pathlib import Path
import re,json,statistics as st
r=Path.cwd();out=r/'outputs/command-startup-deep';results={}
for label in ['deep-before-fixed','deep-after','deep-marked-before','deep-marked-after','deep-scoped-after','deep-scoped-retained']:
 p=out/(label+'.csv')
 if not p.exists():continue
 rows=[]
 for block in p.read_text().split('CASE ')[1:]:
  first,*lines=block.splitlines();i,run,case=first.split(' ',2);record={'case':case,'run':int(run),'metrics':dict((k,int(v)) for k,v in re.findall(r'(\w+)=(-?\d+)',lines[0])),'stages':{}}
  for line in lines[1:]:
   m=re.fullmatch(r'(\w+)=(\d+) native=(\d+) alloc=(\d+)',line)
   if m:record['stages'][m[1]]=dict(zip(['ticks','native','alloc'],map(int,m.groups()[1:])))
   if line.startswith('calls '):record['calls']={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
   if line.startswith('extra '):record['extra_calls']={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
  assert record['metrics']['status']==0 and record['metrics']['remaining']==0,record
  assert sum(s['ticks'] for s in record['stages'].values())==record['metrics']['total'],record
  rows.append(record)
 assert len(rows)==(16 if "scoped" in label else 12 if "marked" in label else 36)
 results[label]=rows
 for case in dict.fromkeys(x['case'] for x in rows):
  v=[x for x in rows if x['case']==case];print(label,case,'first',v[0]['metrics']['total'],'warm',st.median(x['metrics']['total'] for x in v[1:]),'native',st.median(sum(y['native'] for y in x['stages'].values()) for x in v[1:]))
p=out/'deep-time-after.csv'
if p.exists():
 rows=[];cases=[':','pwd','basename /tmp/example','ls /tmp/p2-text','cat /tmp/p2-text','awk BEGIN print','basename /tmp/example | cat']
 for block in p.read_text().split('TIMEPROFILE ')[1:]:
  first,*lines=block.splitlines();i=int(first);record={'case':cases[i//4],'run':i%4,'metrics':dict((k,int(v)) for k,v in re.findall(r'(\w+)=(-?\d+)',lines[0])),'stages':{}}
  for line in lines[1:]:
   m=re.fullmatch(r'(\w+)=(\d+) native=(\d+) alloc=(\d+)',line)
   if m:record['stages'][m[1]]=dict(zip(['ticks','native','alloc'],map(int,m.groups()[1:])))
   for key,prefix in [('calls','calls '),('extra_calls','extra ')]:
    if line.startswith(prefix):record[key]={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
  assert record['metrics']['status']==0 and record['metrics']['remaining']==0,record
  assert sum(s['ticks'] for s in record['stages'].values())==record['metrics']['total'],record
  rows.append(record)
 assert len(rows)==28
 results['deep-time-after']=rows
 for case in cases:
  v=[x for x in rows if x['case']==case];print('deep-time-after',case,'first',v[0]['metrics']['total'],'batches',[x['metrics']['total'] for x in v[1:]])
for label in ['deep-normal-original','deep-normal-before','deep-normal-after']:
 p=out/(label+'.csv')
 if not p.exists():continue
 s=p.read_text();assert all(t in s for t in ('base=0','pipe=0','missing=1','invalid=2','STARTUP DONE'))
 assert not re.search(r'remaining=[1-9]',s);data={}
 for part in s.split('CASE ')[1:]:
  name=part.splitlines()[0];name=name+' | cat' if name in data else name;pairs=re.findall(r'real (\d+)\.(\d+) s',part)
  ticks=[next(t for t in range(int(a)*60,(int(a)+1)*60) if (t%60)*100//60==int(b)) for a,b in pairs];assert len(ticks)==4,(name,ticks)
  data[name]={'first':ticks[0],'batches':ticks[1:],'median':st.median(ticks[1:])}
 results[label]=data;print(label,data)
(out/'measurements.json').write_text(json.dumps(results,indent=2)+'\n')
