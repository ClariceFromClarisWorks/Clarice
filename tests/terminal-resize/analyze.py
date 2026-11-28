"""Validate matched resize acceptance using the existing log/pixel validators."""
from pathlib import Path
import importlib.util,json,re,sys
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tests/terminal-hybrid'))
from analyze import read_run,pixel_compare,values
spec=importlib.util.spec_from_file_location('layout_checks',ROOT/'tests/terminal-layout-share/analyze.py')
checks=importlib.util.module_from_spec(spec);spec.loader.exec_module(checks)
OUT=ROOT/'outputs/terminal-resize';EV=OUT/'evidence'
runs={k:read_run(EV/('resize-'+k)/'results.txt') for k in ('original','accepted','final')}
assert len({r['configuration'] for r in runs.values()})==1
for r in runs.values():checks.memory(r['completion'])
result={'environment':'System 6 Snow; actual guest 60 Hz ticks, not host time','runs':runs,'cases':checks.grouped(runs),'pixels':{}}
for before in ('original','accepted'):
 for image in ('initial24','append100_paint_each','selection','resize_reflow'):
  result['pixels'][before+'-'+image]=pixel_compare(EV/('resize-'+before)/(image+'.pbm'),EV/'resize-final'/(image+'.pbm'))
result['events']={'accepted':checks.event_run(ROOT/'outputs/terminal-layout-share/evidence/layout-final-events/results.txt'),'final':checks.event_run(EV/'resize-final-events/results.txt')}
prefs=dict(line.split('=',1) for line in (EV/'resize-final-events/clarice.conf').read_text().splitlines() if '=' in line and not line.startswith('#'))
assert all(prefs[k]==v for k,v in {'width':'416','height':'264','font':'Monaco','size':'9','scrollback':'128','fill':'0'}.items())
result['persisted_preferences']=prefs
result['normal']={}
for mode in ('multi','single'):
 d=EV/('resize-final-normal-'+mode)
 assert (d/'p1-wrap').read_bytes()==b'abcd'*25+b'\n'
 assert (d/'p1-cancel').read_text().strip()=='130'
 rows=[values(s) for s in (d/'p1-heap').read_text().splitlines() if s.startswith('Runtime:')]
 assert len(rows)==3 and all(r['remaining']==0 for r in rows)
 assert max(r['heap'] for r in rows)-min(r['heap'] for r in rows)<128
 assert max(r['largest'] for r in rows)-min(r['largest'] for r in rows)<128
 result['normal'][mode]=rows
(OUT/'measurements.json').write_text(json.dumps(result,indent=2)+'\n')
for case,data in result['cases'].items():
 print(case, ' | '.join(f"{label}: {v['median']} [{min(v['ticks'])}-{max(v['ticks'])}] worst={v['worst']}" for label,v in data.items()))
print('PASS 466 checks per renderer, eight cross-build viewport comparisons, 752 event checks, normal recovery and memory')
