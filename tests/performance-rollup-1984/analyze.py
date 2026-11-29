from pathlib import Path
import re,json,statistics as st
r=Path.cwd();out=r/'outputs/performance-rollup-1984';base=r.parent/'Clarice-Rollup-Baseline/outputs/performance-rollup-1984'
def ticks(a,b):return next(t for t in range(int(a)*60,(int(a)+1)*60) if t%60*100//60==int(b))
x={}
for label,d,prefix in [('before',base,'rollup-base'),('after',out,'rollup-candidate')]:
 s=(d/f'ordinary-{prefix}-ordinary.txt').read_text();assert s.count('status:0')==30 and 'remaining=0' in s
 rows=re.findall(r'CASE (\d+) (\d+)\nreal (\d+)\.(\d+) s\nstatus:0',s)
 data={}
 names=['ten-pwd-large-context','ten-basename-large-context','ten-ls-large-context','full-verify','100-appends','sort-8k','sort-64k','sed-literal-8k','awk-8k','grep-8k']
 for i,n in enumerate(names):
  samples=[ticks(a,b) for run,c,a,b in rows if int(c)==i];assert len(samples)==3;data[n]={'ticks':samples,'median':st.median(samples)}
 s=(d/f'small-{prefix}-small2.txt').read_text();v=[ticks(a,b) for a,b in re.findall(r'real (\d+)\.(\d+) s',s)];assert len(v)==12
 for i,n in enumerate(['ten-pwd','ten-basename','ten-ls','sort64-small-context']):
  samples=v[i::4];data[n]={'ticks':samples,'median':st.median(samples)}
 x[label]=data
(out/'benchmarks.json').write_text(json.dumps(x,indent=2)+'\n')
for name in x['before']:
 b=x['before'][name]['median'];a=x['after'][name]['median'];print(name,b,a,round((b-a)*100/b,2))
