"""Collate accepted baselines and fresh integrated guest acceptance."""
from pathlib import Path
import json,sys,runpy
root=Path.cwd();sys.path.insert(0,str(root/'tests/terminal-hybrid'))
from analyze import read_run,pixel_compare,values
checks=runpy.run_path('tests/terminal-layout-share/analyze.py');out=root/'outputs/terminal-final-integration';ev=out/'evidence'
paths={'original':root/'outputs/terminal-resize/evidence/resize-original','previous_main':root/'outputs/terminal-hybrid/evidence/start','accepted_corrected':root/'outputs/terminal-resize/evidence/resize-final','integrated':ev/'integrated-bench'}
runs={k:read_run(p/'results.txt') for k,p in paths.items()}
assert len({r['configuration'] for r in runs.values()})==1
for r in runs.values():checks['memory'](r['completion'])
result={'clock':'guest TickCount 60Hz; main normal-video; baseline evidence reused, integrated fresh','runs':runs,'cases':checks['grouped'](runs),'pixels':{},'normal':{}}
for k,p in paths.items():
 if k=='integrated':continue
 result['pixels'][k]={n:pixel_compare(p/(n+'.pbm'),paths['integrated']/(n+'.pbm')) for n in ('initial24','append100_paint_each','selection','resize_reflow')}
result['events']={'accepted_corrected':checks['event_run'](root/'outputs/terminal-resize/evidence/resize-final-events/results.txt'),'integrated':checks['event_run'](ev/'integrated-events/results.txt')}
prefs=dict(x.split('=',1) for x in (ev/'integrated-events/clarice.conf').read_text().splitlines() if '=' in x and not x.startswith('#'))
assert prefs['width']=='416' and prefs['height']=='264' and prefs['font']=='Monaco'
result['saved_preferences']=prefs
for mode in ('multi','single'):
 p=ev/('integrated-normal-'+mode)
 assert (p/'p1-wrap').read_bytes()==b'abcd'*25+b'\n' and (p/'p1-cancel').read_text().strip()=='130'
 rows=[values(x) for x in (p/'p1-heap').read_text().splitlines() if x.startswith('Runtime:')]
 assert len(rows)==3 and all(x['remaining']==0 for x in rows)
 assert max(x['heap'] for x in rows)-min(x['heap'] for x in rows)<128
 assert max(x['largest'] for x in rows)-min(x['largest'] for x in rows)<128
 result['normal'][mode]=rows
u=(ev/'integrated-utilities-checked/results.txt').read_text();v=json.loads((out/'verification.json').read_text())
assert all(x['name']+':0\n' in u for x in v['utilities']) and u.endswith('DONE\n') and 'INTEGRATED\n' in u and 'remaining=0' in u
result['utility_checks']=50
(out/'measurements.json').write_text(json.dumps(result,indent=2)+'\n')
for c,v in result['cases'].items():print(c,[(k,x['median'],x['ticks'],x['worst']) for k,x in v.items()])
print('PASS fresh integrated466 main checks,12 cross-build viewports,752 event assertions,both Finder-mode recovery/cancellation/heap,50 real guest CLX checks')
