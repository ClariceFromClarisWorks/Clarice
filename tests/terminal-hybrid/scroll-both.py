"""Validate the bidirectional prepared-scroll follow-up against accepted evidence."""
from pathlib import Path
import ast
import hashlib
import json
import re
import statistics
import struct

from analyze import ROOT, EV as BASE, read_run, read_te32k, pixel_compare, values

OUT = ROOT / 'outputs/terminal-hybrid/scroll-both'
EV = OUT / 'evidence'
runs = {name: read_run(BASE/name/'results.txt')
        for name in ('production', 'hybrid-phase1-matched', 'hybrid-a')}
runs['hybrid-b'] = read_run(EV/'hybrid-b/results.txt')
runs['te32k'] = read_te32k()
config = runs['hybrid-a']['configuration'].split(' ', 1)[1]
assert all(run['configuration'].split(' ', 1)[1] == config for run in runs.values())
result = {'clock': 'guest TickCount; System 6 Snow, not physical hardware',
          'base_commit': 'ce478aa6b39499f38e316f6111d2a03fcd6cbee5',
          'benchmarks': {}, 'cross_pixels': {}, 'normal': {}}
for case in dict.fromkeys(row['case'] for row in runs['hybrid-b']['records']):
    entry = {}
    for name, run in runs.items():
        rows = [row for row in run['records'] if row['case'] == case]
        assert sorted(row['pass'] for row in rows) == [0, 1, 2]
        entry[name] = {'n': rows[0]['n'], 'ticks': [row['ticks'] for row in rows],
                       'median': statistics.median(row['ticks'] for row in rows),
                       'first': [row['first'] for row in rows],
                       'worst': max(row['worst'] for row in rows),
                       'allocations': sorted({row['alloc'] for row in rows})}
    assert len({row['n'] for row in entry.values()}) == 1
    result['benchmarks'][case] = entry
end = runs['hybrid-b']['completion']
assert end['largest_before'] == end['largest_after']
assert abs(end['heap_after'] - end['heap_before']) < 128
result['completion'] = end
for case in ('initial24', 'append100_paint_each', 'selection', 'resize_reflow'):
    result['cross_pixels'][case] = pixel_compare(
        BASE/'hybrid-a'/(case+'.pbm'), EV/'hybrid-b'/(case+'.pbm'))

text = (EV/'hybrid-b-events-verified/results.txt').read_text()
assert not re.search(r'^(FAIL |DIFF )', text, re.M)
assert re.search(r'^failures=0 heap=\d+$', text, re.M)
assert len(re.findall(r'^PASS ', text, re.M)) == 752
events = {'checks': 752, 'cases': {},
          'finder_ticks': [int(x) for x in re.findall(
              r'^RESUME event-to-last-paint=(\d+)', text, re.M)]}
assert len(events['finder_ticks']) == 3
for line in text.splitlines():
    if line.startswith('RESP ') and ' trial=' in line:
        events['cases'].setdefault(line.split()[1], []).append(values(line))
    if line.startswith('RESP heap-start='):
        events['memory'] = values(line)
    if line.startswith('COMMAND '):
        assert values(line)['status'] == 0
assert len(events['cases']) == 15
assert all(sorted(row['trial'] for row in rows) == [1, 2, 3]
           for rows in events['cases'].values())
assert abs(events['memory']['largest-start'] - events['memory']['largest-end']) < 128
assert abs(events['memory']['heap-start'] - events['memory']['heap-end']) < 128
result['events'] = events

lines = (EV/'hybrid-b-events-verified/arrows.txt').read_text().splitlines()
arrows = [values(line) for line in lines if line.startswith('theme=')]
assert len(arrows) == 24
for theme in range(2):
    for down in range(2):
        for variant in range(2):
            rows = [row for row in arrows if
                    (row['theme'], row['down'], row['new']) == (theme, down, variant)]
            assert sorted(row['repeat'] for row in rows) == [0, 1, 2]
            assert all(row['prepared'] == 24*variant for row in rows)
end = values(lines[-1])
assert end == {'checks': 96, 'prepared_unchanged': 24, 'failures': 0, 'cancelled': 0}
result['arrows'] = {'records': arrows, 'completion': end}

for mode in ('multi', 'single'):
    directory = EV / ('hybrid-b-normal-'+mode)
    assert (directory/'p1-wrap').read_bytes() == b'abcd'*25+b'\n'
    assert (directory/'p1-cancel').read_text().strip() == '130'
    rows = [values(line) for line in (directory/'p1-heap').read_text().splitlines()
            if line.startswith('Runtime:')]
    assert len(rows) == 3 and all(row['remaining'] == 0 for row in rows)
    assert max(row['heap'] for row in rows)-min(row['heap'] for row in rows) < 128
    assert max(row['largest'] for row in rows)-min(row['largest'] for row in rows) < 128
    result['normal'][mode] = rows

# Reuse the existing pure parser without executing its older dataset driver.
parser_path = ROOT / 'tests/terminal-phase2/size.py'
parser = next(node for node in ast.parse(parser_path.read_text()).body
              if isinstance(node, ast.FunctionDef) and node.name == 'resources')
exec(compile(ast.Module(body=[parser], type_ignores=[]), str(parser_path), 'exec'))
artifacts, resources_by_build = {}, {}
for name in ('hybrid-a-normal', 'hybrid-b-normal', 'hybrid-b-bench', 'hybrid-b-events'):
    path = ROOT/'work'/name/'Clarice.bin'
    binary, fork, rs = resources(path)
    resources_by_build[name] = rs
    artifacts[name] = {'path': str(path), 'bytes': len(binary),
                       'sha256': hashlib.sha256(binary).hexdigest(),
                       'resource_bytes': len(fork),
                       'resource_sha256': hashlib.sha256(fork).hexdigest(),
                       'CODE1_bytes': len(rs['CODE:1']),
                       'CODE1_sha256': hashlib.sha256(rs['CODE:1']).hexdigest()}
before, after = (resources_by_build[name] for name in ('hybrid-a-normal', 'hybrid-b-normal'))
assert before.keys() == after.keys()
assert [key for key in before if before[key] != after[key]] == ['CODE:1']
result['artifacts'] = artifacts
result['CODE_delta'] = len(after['CODE:1'])-len(before['CODE:1'])

provenance = json.loads((ROOT/'outputs/terminal-hybrid/provenance.json').read_text())
for record in provenance['environment'].values():
    assert hashlib.sha256(Path(record['path']).read_bytes()).hexdigest() == record['sha256']
result['environment'] = provenance['environment']
(OUT/'measurements.json').write_text(json.dumps(result, indent=2)+'\n')
for case, entry in result['benchmarks'].items():
    print(case, ' '.join(name+'='+str(row['median']) for name, row in entry.items()))
print('PASS matched timings, pixels, bidirectional guards, event recovery, heap and artifacts')
