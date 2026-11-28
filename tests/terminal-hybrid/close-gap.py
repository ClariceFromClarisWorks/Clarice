"""Validate the bounded small-update candidate and preserve rejected trials."""
from pathlib import Path
import ast
import hashlib
import json
import re
import statistics
import struct
from analyze import ROOT, EV as BASE, read_run, read_te32k, pixel_compare, values, read_exposure

OUT = ROOT/'outputs/terminal-hybrid/close-gap'
EV = OUT/'evidence'
PREVIOUS = ROOT/'outputs/terminal-hybrid/scroll-both/evidence'


def focused(path, checks, cases):
    lines = path.read_text().splitlines()
    rows = [values(line) for line in lines if line.startswith('pass=')]
    replay = [values(line) for line in lines if line.startswith('replay=')]
    end = values(lines[-1])
    assert lines[-1].startswith('END ') and end['checks'] == checks, path
    assert len(rows) == 3*len(cases) and len(replay) == len(cases), path
    assert all(row['pixel'] == row['model'] == 0 for row in rows)
    assert all(row['pixel_failures'] == row['model'] == 0 for row in replay)
    assert all(end[key] == 0 for key in ('pixel_failures', 'model_errors', 'io_errors', 'exposure_errors'))
    assert len(rows)+sum(row['frames'] for row in replay) == checks
    assert end['largest_before'] == end['largest_after']
    assert abs(end['heap_after']-end['heap_before']) < 128
    assert {row['case'] for row in rows} == set(cases)
    return {'records': rows, 'completion': end,
            'profiles': [values(line) for line in lines if line.startswith('PROFILE ')]}


def grouped(runs):
    result = {}
    for case in dict.fromkeys(row['case'] for row in next(iter(runs.values()))['records']):
        result[case] = {}
        for label, run in runs.items():
            rows = [row for row in run['records'] if row['case'] == case]
            assert sorted(row['pass'] for row in rows) == [0, 1, 2]
            result[case][label] = {'n': rows[0]['n'], 'ticks': [row['ticks'] for row in rows],
                'median': statistics.median(row['ticks'] for row in rows),
                'first': [row['first'] for row in rows], 'worst': max(row['worst'] for row in rows),
                'allocations': sorted({row['alloc'] for row in rows})}
        assert len({row['n'] for row in result[case].values()}) == 1
    return result


def events(path):
    text = path.read_text()
    assert not re.search(r'^(FAIL |DIFF )', text, re.M)
    assert re.search(r'^failures=0 heap=\d+$', text, re.M)
    assert len(re.findall(r'^PASS ', text, re.M)) == 752
    result = {'checks': 752, 'cases': {}, 'finder_ticks': [int(x) for x in re.findall(
        r'^RESUME event-to-last-paint=(\d+)', text, re.M)]}
    assert len(result['finder_ticks']) == 3
    for line in text.splitlines():
        if line.startswith('RESP ') and ' trial=' in line:
            result['cases'].setdefault(line.split()[1], []).append(values(line))
        if line.startswith('RESP heap-start='): result['memory'] = values(line)
        if line.startswith('COMMAND '): assert values(line)['status'] == 0
    assert len(result['cases']) == 15
    assert all(sorted(row['trial'] for row in rows) == [1, 2, 3] for rows in result['cases'].values())
    m = result['memory']
    assert abs(m['largest-start']-m['largest-end']) < 128
    assert abs(m['heap-start']-m['heap-end']) < 128
    return result


runs = {name: read_run(BASE/name/'results.txt') for name in ('production', 'hybrid-phase1-matched')}
runs['previous'] = read_run(PREVIOUS/'hybrid-b/results.txt')
runs['candidate'] = read_run(EV/'hybrid-c-bench/results.txt')
runs['te32k'] = read_te32k()
config = runs['previous']['configuration'].split(' ', 1)[1]
assert all(run['configuration'].split(' ', 1)[1] == config for run in runs.values())
result = {'clock': 'Guest TickCount at 60 Hz; Snow emulator, not physical hardware',
          'base_commit': '82bace4', 'benchmarks': grouped(runs),
          'completion': runs['candidate']['completion'], 'cross_pixels': {}}
end = result['completion']
assert end['largest_before'] == end['largest_after'] and abs(end['heap_after']-end['heap_before']) < 128
for case in ('initial24', 'append100_paint_each', 'selection', 'resize_reflow'):
    result['cross_pixels'][case] = pixel_compare(PREVIOUS/'hybrid-b'/(case+'.pbm'), EV/'hybrid-c-bench'/(case+'.pbm'))

history = {name: focused(EV/('hybrid-c-'+label)/'results.txt', 103, ['insert_delete'])
           for name, label in [('previous', 'before-history'), ('candidate', 'history')]}
result['populated_window'] = {'benchmarks': grouped(history), 'runs': history,
    'scope': '100 completed lines before editing; separate fixture, no TE32K comparison'}
trials = {name: focused(EV/('hybrid-c-'+name+'-profile')/'results.txt', 157,
                       ['scroll1', 'insert_delete', 'sparse_scroll1'])
          for name in ('before', 'prepare', 'port', 'short', 'input')}
result['instrumented_trials'] = {'benchmarks': grouped(trials), 'runs': trials,
    'phase_order': ['layout', 'compose', 'history', 'input', 'retained', 'glyph-init', 'planes', 'paint'],
    'decision': 'Port-state and short-suffix experiments rejected; input-only bound retained. Profiling overhead included.'}
result['prepare_only_trial'] = read_run(EV/'hybrid-c-prepare-bench/results.txt')
result['events'] = {'previous': events(PREVIOUS/'hybrid-b-events-verified/results.txt'),
                    'candidate': events(EV/'hybrid-c-events/results.txt')}
lines = (EV/'hybrid-c-events/arrows.txt').read_text().splitlines()
arrows = [values(line) for line in lines if line.startswith('theme=')]
assert len(arrows) == 24
for row in arrows: assert row['prepared'] == 24*row['new']
assert values(lines[-1]) == {'checks': 96, 'prepared_unchanged': 24, 'failures': 0, 'cancelled': 0}
small = next(values(line) for line in lines if line.startswith('SMALL_ROWS '))
edits = next(values(line) for line in lines if line.startswith('INPUT_ROWS '))
assert small == {'checks': 32, 'failures': 0} and edits == {'checks': 16, 'failures': 0}
result['guards'] = {'directional_records': arrows, 'directional': values(lines[-1]), 'history': small, 'input': edits}

result['exposure'] = {'previous': read_exposure(BASE/'hybrid-a-exposure/results.txt'),
                      'candidate': read_exposure(EV/'hybrid-c-exposure/results.txt')}
result['first'] = {}
for name, path in [('previous', BASE/'hybrid-a-first/results.txt'), ('candidate', EV/'hybrid-c-first/results.txt')]:
    s = path.read_text();assert s.endswith('FIRST-END failures=0\n') and 'FAIL ' not in s
    result['first'][name] = [values(line) for line in s.splitlines() if line.startswith('COMMAND ')]
    assert len(result['first'][name]) == 6 and all(row['status'] == 0 for row in result['first'][name])
result['normal'] = {}
for mode in ('multi', 'single'):
    d = EV/('hybrid-c-normal-'+mode)
    assert (d/'p1-wrap').read_bytes() == b'abcd'*25+b'\n'
    assert (d/'p1-cancel').read_text().strip() == '130'
    rows = [values(line) for line in (d/'p1-heap').read_text().splitlines() if line.startswith('Runtime:')]
    assert len(rows) == 3 and all(row['remaining'] == 0 for row in rows)
    assert max(row['heap'] for row in rows)-min(row['heap'] for row in rows) < 128
    assert max(row['largest'] for row in rows)-min(row['largest'] for row in rows) < 128
    result['normal'][mode] = rows

parser_path = ROOT/'tests/terminal-phase2/size.py'
node = next(n for n in ast.parse(parser_path.read_text()).body if isinstance(n, ast.FunctionDef) and n.name == 'resources')
exec(compile(ast.Module(body=[node], type_ignores=[]), str(parser_path), 'exec'))
artifacts, forks = {}, {}
for name in ['hybrid-b-normal']+['hybrid-c-'+s for s in ('normal', 'bench', 'events', 'first', 'exposure', 'history', 'before-history', 'before-profile', 'prepare-profile', 'prepare-bench', 'port-profile', 'short-profile', 'input-profile')]:
    path = ROOT/'work'/name/'Clarice.bin'; binary, fork, rs = resources(path);forks[name] = rs
    artifacts[name] = {'path': str(path), 'bytes': len(binary), 'sha256': hashlib.sha256(binary).hexdigest(),
        'resource_bytes': len(fork), 'resource_sha256': hashlib.sha256(fork).hexdigest(),
        'CODE1_bytes': len(rs['CODE:1']), 'CODE1_sha256': hashlib.sha256(rs['CODE:1']).hexdigest()}
a,b = forks['hybrid-b-normal'], forks['hybrid-c-normal']
assert a.keys() == b.keys() and [k for k in a if a[k] != b[k]] == ['CODE:1']
assert all(marker not in b['CODE:1'] for marker in
           (b'INPUT_ROWS checks=', b'SMALL_ROWS checks=', b'variant=edit-after-100'))
result['artifacts'] = artifacts
result['CODE_delta'] = len(b['CODE:1'])-len(a['CODE:1'])
result['memory_cost'] = {'BSS_before': 41452, 'BSS_after': 41464, 'paint_frame_before': 6788,
                        'paint_frame_after': 6788, 'compose_frame_before': 164, 'compose_frame_after': 176,
                        'new_buffers': 0, 'new_explicit_allocation_calls': 0}
provenance = json.loads((ROOT/'outputs/terminal-hybrid/provenance.json').read_text())
for record in provenance['environment'].values():
    assert hashlib.sha256(Path(record['path']).read_bytes()).hexdigest() == record['sha256']
result['environment'] = provenance['environment']
for name, digest in json.loads((OUT/'candidate-source.json').read_text()).items():
    assert hashlib.sha256((ROOT/name).read_bytes()).hexdigest() == digest, name
(OUT/'measurements.json').write_text(json.dumps(result, indent=2)+'\n')
for case, entry in result['benchmarks'].items():
    print(case, ' '.join(name+'='+str(row['median']) for name,row in entry.items()))
print('PASS complete matched clocks, all pixel/model guards, recovery, heap, artifacts and source identity')
