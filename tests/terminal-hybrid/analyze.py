"""Collate accepted and fresh guest-clock evidence without timing host captures.

Complete-log and viewport checks follow terminal-se-validation/analyze.py.
Existing raw baselines are copied with provenance, never rewritten.
"""
from pathlib import Path
import json
import re
import statistics

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'outputs/terminal-hybrid'
EV = OUT / 'evidence'


def values(line):
    return {k: int(v) if re.fullmatch(r'-?\d+', v) else v
            for k, v in re.findall(r'([\w-]+)=([^ ]+)', line)}


def read_run(path):
    lines = path.read_text().splitlines()
    rows = [values(line) for line in lines
            if line.startswith('pass=') and ' pixel=' in line]
    replay = [values(line) for line in lines if line.startswith('replay=')]
    assert len(rows) == 42 and len(replay) == 14, path
    assert all(r['pixel'] == r['model'] == 0 for r in rows), path
    assert all(r['pixel_failures'] == r['model'] == 0 for r in replay), path
    assert lines[-1].startswith('END '), path
    end = values(lines[-1])
    assert end['checks'] == 466, (path, end)
    assert all(end[k] == 0 for k in
               ('pixel_failures', 'model_errors', 'io_errors', 'exposure_errors'))
    assert sum(r['frames'] for r in replay) + len(rows) == end['checks']
    return {'configuration': lines[0], 'records': rows, 'completion': end}


def read_te32k():
    # The accepted comparison replaces four early cases with corrected focus
    # runs and adds sparse cases there. Follow its original acceptance mapping.
    replaced = {'append1', 'append100_paint_each', 'append100_paint_once', 'expose_quarter'}
    records, replays, endings = [], [], []
    configuration = None
    for name, path, count in [
            ('main', ROOT/'outputs/te32k/TE32K-results.txt', 36),
            ('focus', ROOT/'outputs/te32k/focus/TE32K-results.txt', 18)]:
        lines = path.read_text().splitlines()
        if configuration is None:
            configuration = lines[0]
        assert configuration == lines[0]
        rows = [values(line) for line in lines if line.startswith('pass=')]
        replay = [values(line) for line in lines if line.startswith('replay=')]
        ends = [values(line) for line in lines if line.startswith('END ')]
        assert len(rows) == count and len(ends) == 1
        assert all(r['pixel'] == r['model'] == 0 for r in rows)
        assert all(r['pixel_failures'] == r['model'] == 0 for r in replay)
        assert all(ends[0].get(k, 0) == 0 for k in
                   ('pixel_failures', 'model_errors', 'io_errors', 'exposure_errors'))
        assert len(rows) + sum(r['frames'] for r in replay) == ends[0]['checks']
        records.extend(r for r in rows if name != 'main' or r['case'] not in replaced)
        replays.extend(r for r in replay if name != 'main' or r['replay'] not in replaced)
        endings.append({'run': name, **ends[0]})
        if name == 'focus':
            large = [values(line) for line in lines if line.startswith('over32k bytes=')]
            assert len(large) == 1 and large[0]['pixel'] == large[0]['model'] == 0
    assert len(records) == 42 and len(replays) == 14
    assert len(records) + sum(r['frames'] for r in replays) == 466
    return {'configuration': configuration, 'records': records, 'completion': endings,
            'accepted_checks': 466, 'mapping': 'Original TE32K main plus corrected focus cases'}


def pixel_compare(a, b):
    pictures = []
    for path in (a, b):
        header, dimensions, pixels = path.read_bytes().split(b'\n', 2)
        assert header == b'P4' and dimensions == b'512 342' and len(pixels) == 21888
        pictures.append(pixels)
    differences = sum(bool((pictures[0][y*64+x//8] ^ pictures[1][y*64+x//8]) &
                           (128 >> (x & 7)))
                      for y in range(41, 305) for x in range(7, 403))
    assert differences == 0, (a, b, differences)
    return {'pixels': 104544, 'differences': differences}


def read_exposure(path):
    lines = path.read_text().splitlines()
    rows = [values(line) for line in lines if line.startswith('EXPOSE ')]
    assert len(rows) == 72 and len({r['case'] for r in rows}) == 24
    assert all(r['pixel'] == r['model'] == r['protected'] == 0 and
               r['alloc'] == '0,0,0,0,0,0,0' for r in rows)
    end = values(lines[-1])
    assert lines[-1].startswith('END ') and end['checks'] == 450
    assert sum(r['n'] for r in rows) == 450
    assert all(end[k] == 0 for k in ('pixel_failures', 'model_errors', 'io_errors',
                                    'exposure_errors', 'protected_errors'))
    assert end['largest_before'] == end['largest_after']
    assert abs(end['heap_after']-end['heap_before']) < 128
    return {'records': rows, 'completion': end}


def main():
    labels = ['production', 'hybrid-phase1-matched', 'start', 'hybrid-a']
    runs = {label: read_run(EV / label / 'results.txt') for label in labels}
    runs['te32k'] = read_te32k()
    config = runs['production']['configuration'].split(' ', 1)[1]
    assert all(run['configuration'].split(' ', 1)[1] == config for run in runs.values())
    result = {'timing': 'Macintosh TickCount at 60 Hz; emulator evidence only',
              'runs': runs, 'benchmarks': {}, 'cross_pixels': {}, 'events': {},
              'commands': {}, 'normal': {}}
    cases = list(dict.fromkeys(r['case'] for r in runs['production']['records']))
    for case in cases:
        entry = {}
        for label, run in runs.items():
            rows = [r for r in run['records'] if r['case'] == case]
            assert sorted(r['pass'] for r in rows) == [0, 1, 2]
            assert len({r['n'] for r in rows}) == 1
            ticks = [r['ticks'] for r in rows]
            entry[label] = {'n': rows[0]['n'], 'ticks': ticks,
                            'median': statistics.median(ticks),
                            'first': [r['first'] for r in rows],
                            'worst': max(r['worst'] for r in rows),
                            'alloc': sorted({r['alloc'] for r in rows})}
        assert len({v['n'] for v in entry.values()}) == 1
        for label in ['production', 'hybrid-phase1-matched', 'start', 'te32k']:
            entry['percent_vs_' + label] = round(
                100*(entry['hybrid-a']['median']/entry[label]['median']-1), 2)
        result['benchmarks'][case] = entry
    for label in labels[:-1]:
        assert runs[label]['completion']['largest_before'] == runs[label]['completion']['largest_after']
        result['cross_pixels'][label] = {
            case: pixel_compare(EV/label/(case+'.pbm'), EV/'hybrid-a'/(case+'.pbm'))
            for case in ('initial24', 'append100_paint_each', 'selection', 'resize_reflow')}
    end = runs['hybrid-a']['completion']
    assert end['largest_before'] == end['largest_after'] and end['heap_after'] >= end['heap_before']

    for label in ['production-events', 'phase1-events', 'hybrid-a-events']:
        text = (EV/label/'results.txt').read_text()
        failures = re.findall(r'^FAIL (.*)$', text, re.M)
        if label == 'production-events':
            # Preserve the known historical grow-box restoration failure.
            assert failures == ['native gesture restoration']
            assert re.search(r'^failures=1 heap=\d+$', text, re.M)
        else:
            assert not failures and not re.search(r'^DIFF ', text, re.M)
            assert re.search(r'^failures=0 heap=\d+$', text, re.M)
        entry = {'failures': failures, 'checks': len(re.findall(r'^PASS ', text, re.M)),
                 'finder': [int(v) for v in re.findall(r'^RESUME event-to-last-paint=(\d+)', text, re.M)],
                 'cases': {}, 'commands': []}
        assert len(entry['finder']) == 3
        for line in text.splitlines():
            if line.startswith('RESP ') and ' trial=' in line:
                entry['cases'].setdefault(line.split()[1], []).append(values(line))
            if line.startswith('COMMAND '):
                row = values(line); row['command'] = line.split()[1]
                assert row['status'] == 0
                entry['commands'].append(row)
            if line.startswith('RESP heap-start='):
                entry['memory'] = values(line)
        assert len(entry['cases']) == 15
        assert all(sorted(r['trial'] for r in rows) == [1, 2, 3]
                   for rows in entry['cases'].values())
        result['events'][label] = entry
    assert result['events']['hybrid-a-events']['checks'] == 752
    for label in ['phase1-first', 'hybrid-a-first']:
        text = (EV/label/'results.txt').read_text()
        assert text.endswith('FIRST-END failures=0\n') and 'FAIL ' not in text
        rows = []
        for line in text.splitlines():
            if line.startswith('COMMAND '):
                row = values(line); row['command'] = line.split()[1]
                assert row['status'] == 0
                rows.append(row)
        assert len(rows) == 6 and len(re.findall(r'^PASS ', text, re.M)) == 18
        result['commands'][label] = rows
    for mode in ['multi', 'single']:
        label = 'hybrid-a-normal-' + mode
        directory = EV / label
        assert (directory/'p1-wrap').read_bytes() == b'abcd'*25+b'\n'
        assert (directory/'p1-cancel').read_text().strip() == '130'
        rows = [values(line) for line in (directory/'p1-heap').read_text().splitlines()
                if line.startswith('Runtime:')]
        assert len(rows) == 3 and all(r['remaining'] == 0 for r in rows)
        assert max(r['heap'] for r in rows)-min(r['heap'] for r in rows) < 128
        assert max(r['largest'] for r in rows)-min(r['largest'] for r in rows) < 128
        result['normal'][mode] = rows
    result['profile'] = read_run(EV/'hybrid-a-profile'/'results.txt')
    result['profile']['phases'] = [values(line) for line in
        (EV/'hybrid-a-profile'/'results.txt').read_text().splitlines() if line.startswith('PROFILE ')]
    assert len(result['profile']['phases']) == 42
    result['exposure'] = {
        'start': read_exposure(ROOT/'outputs/terminal-exposure/evidence/medium-accepted/results.txt'),
        'candidate': read_exposure(EV/'hybrid-a-exposure'/'results.txt')}
    assert {r['case'] for r in result['exposure']['start']['records']} == {
        r['case'] for r in result['exposure']['candidate']['records']}
    for label, run in result['exposure'].items():
        for case in {r['case'] for r in run['records']}:
            assert sorted(r['trial'] for r in run['records'] if r['case'] == case) == [0, 1, 2]
    (OUT/'measurements.json').write_text(json.dumps(result, indent=2)+'\n')
    print('| Case | n | Production | Phase 1 | Accepted start | Candidate | TE32K | Candidate worst |')
    print('|---|---:|---:|---:|---:|---:|---:|---:|')
    for case, entry in result['benchmarks'].items():
        columns = [str(entry[label]['median']) for label in [*labels, 'te32k']]
        print('| '+case+' | '+str(entry['hybrid-a']['n'])+' | '+' | '.join(columns)+' | '+str(entry['hybrid-a']['worst'])+' |')
    print('PASS complete benchmark, profile, event, fresh-command, ordinary recovery and memory evidence')


if __name__ == '__main__':
    main()
