"""Validate complete guest evidence and summarise matched trial batches."""
from pathlib import Path
import json,re,statistics

out=Path('outputs/te32k')
def fields(line):
    result={}
    for k,v in re.findall(r'(\w+)=([^\s]+)',line):
        try:result[k]=int(v)
        except ValueError:result[k]=v
    return result

engines={}
for engine in ('TE32K','Core'):
    accepted=[];ends=[];replays=[]
    main=out/f'{engine}-results.txt'
    combined=sum(l.startswith('pass=') for l in main.read_text().splitlines())==36
    runs=[('main',main)]+([('focus',out/'focus'/f'{engine}-results.txt')] if combined else [])
    for run,path in runs:
        lines=path.read_text().splitlines()
        records=[fields(l) for l in lines if l.startswith('pass=')]
        expected=(36 if combined else 42) if run=='main' else 18
        assert len(records)==expected,(engine,run,len(records))
        end=[fields(l) for l in lines if l.startswith('END ')]
        assert len(end)==1,(engine,run,'missing END')
        for k in ('pixel_failures','model_errors','io_errors','exposure_errors'):
            assert end[0].get(k,0)==0,(engine,run,k,end[0].get(k))
        ends.append({'run':run,**end[0]})
        for record in records:
            assert record['pixel']==record['model']==0,record
            if combined and run=='main' and record['case'] in ('append1','append100_paint_each','append100_paint_once','expose_quarter'):continue
            accepted.append({'run':run,**record})
        for line in lines:
            if line.startswith('replay='):
                r=fields(line);assert r['pixel_failures']==r['model']==0,r
                if combined and run=='main' and r['replay'] in ('append1','append100_paint_each','append100_paint_once','expose_quarter'):continue
                replays.append({'run':run,**r})
        if engine=='TE32K' and (run=='focus' or not combined):
            large=[fields(l) for l in lines if l.startswith('over32k bytes=')]
            assert len(large)==1 and large[0]['model']==large[0]['pixel']==0
    cases={}
    for r in accepted:cases.setdefault(r['case'],[]).append(r)
    assert len(cases)==14 and len(replays)==14
    for name,rows in cases.items():
        assert len(rows)==3 and [r['pass'] for r in rows]==[0,1,2]
    engines[engine]={'cases':cases,'end':ends,'replays':replays,'combined_runs':combined,
                     'accepted_pixel_checks':len(accepted)+sum(r['frames'] for r in replays)}

summary=[]
order=('initial24','append1','append100_paint_each','append100_paint_once',
       'scroll1','scroll_page','repeated_pages','expose_quarter','full_redraw',
       'selection','insert_delete','resize_reflow','sparse_full','sparse_scroll1')
for name in order:
    te=engines['TE32K']['cases'][name]
    core=engines['Core']['cases'][name]
    tm=statistics.median(r['ticks'] for r in te);cm=statistics.median(r['ticks'] for r in core)
    summary.append({'case':name,'n':te[0]['n'],'TE32K_ticks':[r['ticks'] for r in te],
                    'Core_ticks':[r['ticks'] for r in core],'TE32K_median':tm,'Core_median':cm,
                    'TE32K_over_Core':round(tm/cm,4)})
(out/'measurements.json').write_text(json.dumps({'summary':summary,'engines':engines},indent=2)+'\n')
table=['| Workload (batch) | TE32K ticks: trials 1 / 2 / 3 | Core ticks: trials 1 / 2 / 3 | Median TE32K/Core |',
       '|---|---:|---:|---:|']
for r in summary:
    t=' / '.join(map(str,r['TE32K_ticks']));c=' / '.join(map(str,r['Core_ticks']))
    table.append(f"| {r['case']} ({r['n']}) | {t} | {c} | {r['TE32K_over_Core']:.2f}× |")
(out/'measurement-table.md').write_text('\n'.join(table)+'\n')
print('\n'.join(table))
print('Accepted pixel checks:',{k:v['accepted_pixel_checks'] for k,v in engines.items()})

# Full-screen PBMs use 64-byte scanlines. Compare only the common text viewport.
def viewport(path):
    b=path.read_bytes();head=b'P4\n512 342\n';assert b.startswith(head)
    b=b[len(head):];assert len(b)==21888
    return tuple((b[y*64+x//8]>>(7-x%8))&1 for y in range(41,305) for x in range(7,403))
cross={}
for case in ('initial24','append100_paint_each','resize_reflow'):
    directory=out/'focus' if case=='append100_paint_each' and engines['TE32K']['combined_runs'] else out
    a=viewport(directory/f'TE32K-{case}.pbm');b=viewport(directory/f'Core-{case}.pbm')
    cross[case]=sum(x!=y for x,y in zip(a,b))
(out/'cross-engine-pixels.json').write_text(json.dumps(cross,indent=2)+'\n')
print('Cross-engine differing pixels:',cross)
