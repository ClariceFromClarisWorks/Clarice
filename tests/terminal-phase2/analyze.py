"""Summarize complete guest operations and validate accepted evidence."""
from pathlib import Path
import json,re,statistics

root=Path.cwd();out=root/'outputs/terminal-phase2';ev=out/'evidence'
def values(line):
    return {k:int(v) if v.isdigit() else v for k,v in re.findall(r'([\w-]+)=([^ ]+)',line)}
result={'benchmarks':{},'events':{},'commands':{},'cross_pixels':{}}
parsed={}
for label in ['baseline','candidate','baseline-profile','candidate-profile']:
    text=(ev/label/'results.txt').read_text();rows=[]
    for line in text.splitlines():
        if line.startswith('pass=') and ' pixel=' in line:
            row=values(line);assert row['pixel']==row['model']==0;rows.append(row)
    assert len(rows)==42
    end=values(text.splitlines()[-1]);assert end['checks']==466
    assert all(end[k]==0 for k in ['pixel_failures','model_errors','io_errors','exposure_errors'])
    assert end['largest_before']==end['largest_after']
    parsed[label]=rows
    result[label+'_cleanup']=end
for case in dict.fromkeys(r['case'] for r in parsed['baseline']):
    obj={}
    for label in ['baseline','candidate']:
        rows=[r for r in parsed[label] if r['case']==case];ticks=[r['ticks'] for r in rows]
        obj[label]={'n':rows[0]['n'],'ticks':ticks,'median':statistics.median(ticks),
                    'worst':max(r['worst'] for r in rows),'alloc':sorted(set(r['alloc'] for r in rows))}
    obj['change_percent']=round(100*(obj['candidate']['median']/obj['baseline']['median']-1),2)
    result['benchmarks'][case]=obj
for label in ['events-before','events-after']:
    text=(ev/label/'results.txt').read_text();assert not re.search(r'^FAIL |^DIFF ',text,re.M)
    assert re.search(r'^failures=0 heap=\d+$',text,re.M)
    result[label+'_checks']=len(re.findall(r'^PASS ',text,re.M))
    result[label+'_finder_ticks']=[int(t) for t in re.findall(r'^RESUME event-to-last-paint=(\d+)',text,re.M)]
    assert len(result[label+'_finder_ticks'])==3
    for line in text.splitlines():
        if line.startswith('RESP ') and ' trial=' in line:
            kind=line.split()[1];result['events'].setdefault(kind,{}).setdefault(label,[]).append(values(line))
        if line.startswith('COMMAND '):
            kind=line.split()[1];row=values(line);assert row['status']==0
            result['commands'].setdefault(kind,{}).setdefault(label,[]).append(row)
for label in ['normal-after-single','normal-after-multi']:
    d=ev/label
    assert (d/'p1-wrap').read_bytes()==b'abcd'*25+b'\n'
    assert (d/'p1-cancel').read_text().strip()=='130'
    text=(d/'p1-heap').read_text();rows=[values(line) for line in text.splitlines() if line.startswith('Runtime:')]
    assert len(rows)==3 and all(r['remaining']==0 for r in rows)
    assert max(r['heap'] for r in rows)-min(r['heap'] for r in rows)<128
    assert max(r['largest'] for r in rows)-min(r['largest'] for r in rows)<128
    result[label+'_memory']=rows
result['fresh_launch']={}
for label in ['first-before','first-after']:
    text=(ev/label/'results.txt').read_text()
    assert text.endswith('FIRST-END failures=0\n') and 'FAIL ' not in text
    rows=[]
    for line in text.splitlines():
        if line.startswith('COMMAND '):
            row=values(line);row['command']=line.split()[1];assert row['status']==0;rows.append(row)
    assert len(rows)==6 and len(re.findall(r'^PASS ',text,re.M))==18
    result['fresh_launch'][label]=rows
for case in ['initial24','append100_paint_each','selection','resize_reflow']:
    a=(ev/'baseline'/(case+'.pbm')).read_bytes().split(b'\n',2)[2]
    b=(ev/'candidate'/(case+'.pbm')).read_bytes().split(b'\n',2)[2]
    differences=0
    for y in range(41,305):
        for x in range(7,403):
            differences+=bool((a[y*64+x//8]^b[y*64+x//8])&(128>>(x&7)))
    assert differences==0,(case,differences)
    result['cross_pixels'][case]={'pixels':396*264,'differences':differences}
(out/'measurements.json').write_text(json.dumps(result,indent=2)+'\n')
print('| Matched operation | Count | Before ticks | After ticks | Worst before → after |')
print('|---|---:|---:|---:|---:|')
for name,d in result['benchmarks'].items():
    a,b=d['baseline'],d['candidate']
    print(f"| {name} | {a['n']} | {a['median']} ({min(a['ticks'])}–{max(a['ticks'])}) | {b['median']} ({min(b['ticks'])}–{max(b['ticks'])}) | {a['worst']} → {b['worst']} |")
print('PASS accepted guest logs, exact before/after viewport pixels, cancellation, command recovery and heap stability')
