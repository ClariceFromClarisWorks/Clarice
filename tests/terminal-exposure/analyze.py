"""Validate the exposure follow-up and summarize complete guest operations."""
from pathlib import Path
import json
import re
import statistics

root = Path.cwd()
out = root / 'outputs/terminal-exposure'
evidence = out / 'evidence'
prior = root / 'outputs/terminal-phase2/evidence'


def values(line):
    return {k: int(v) if v.isdigit() else v
            for k, v in re.findall(r'([\w-]+)=([^ ]+)', line)}


def read_run(path, prefix, rows, checks, protected=False):
    lines = path.read_text().splitlines()
    records = [values(line) for line in lines if line.startswith(prefix) and ' pixel=' in line]
    assert len(records) == rows, (path, len(records))
    assert all(row['pixel'] == row['model'] == 0 for row in records), path
    end = values(lines[-1])
    assert lines[-1].startswith('END ') and end['checks'] == checks, path
    fields = ['pixel_failures', 'model_errors', 'io_errors', 'exposure_errors']
    if protected:
        fields.append('protected_errors')
        assert all(row['protected'] == 0 for row in records), path
    assert all(end[k] == 0 for k in fields), (path, end)
    return records, end


def summarize(before, after):
    result = {}
    assert {r['case'] for r in before} == {r['case'] for r in after}
    for case in dict.fromkeys(r['case'] for r in before):
        entry = {}
        for label, records in [('before', before), ('after', after)]:
            rows = [r for r in records if r['case'] == case]
            assert len(rows) == 3, case
            ticks = [r['ticks'] for r in rows]
            entry[label] = {'n': rows[0]['n'], 'ticks': ticks,
                            'median': statistics.median(ticks),
                            'first': [r['first'] for r in rows],
                            'worst': max(r['worst'] for r in rows),
                            'alloc': sorted({r['alloc'] for r in rows})}
            for key in ['stage', 'compose', 'present', 'native_rows', 'native_glyph',
                        'heap_ready', 'heap_low', 'block_low']:
                if key in rows[0]:
                    entry[label][key] = [r[key] for r in rows]
        entry['change_percent'] = round(100 * (entry['after']['median'] /
                                              entry['before']['median'] - 1), 2)
        result[case] = entry
    return result


result = {}
before, end_before = read_run(evidence/'medium-before/results.txt', 'EXPOSE ', 72, 450, True)
after, end_after = read_run(evidence/'medium-accepted/results.txt', 'EXPOSE ', 72, 450, True)
assert all(r['alloc'] == '0,0,0,0,0,0,0' for r in before+after)
for end in [end_before, end_after]:
    assert end['largest_before'] == end['largest_after']
    assert abs(end['heap_after']-end['heap_before']) < 128
result['exposure'] = summarize(before, after)
result['exposure_cleanup'] = {'before': end_before, 'after': end_after}
before, end_before = read_run(prior/'candidate/results.txt', 'pass=', 42, 466)
after, end_after = read_run(evidence/'medium-accepted-main/results.txt', 'pass=', 42, 466)
for end in [end_before, end_after]:
    assert end['largest_before'] == end['largest_after']
    assert abs(end['heap_after']-end['heap_before']) < 128
result['matched'] = summarize(before, after)
result['matched_cleanup'] = {'before': end_before, 'after': end_after}
result['events'] = {}
for label, path in [('before', prior/'events-after/results.txt'),
                    ('after', evidence/'medium-accepted-events/results.txt')]:
    text = path.read_text()
    assert not re.search(r'^FAIL |^DIFF ', text, re.M), path
    assert re.search(r'^failures=0 heap=\d+$', text, re.M), path
    ticks = [int(n) for n in re.findall(r'^RESUME event-to-last-paint=(\d+)', text, re.M)]
    assert len(ticks) == 3, path
    checks = len(re.findall(r'^PASS ', text, re.M))
    assert checks == 752, (path, checks)
    result['events'][label] = {'assertions': checks, 'finder_ticks': ticks,
                               'responses': [dict(values(line), action=line.split()[1])
                                             for line in text.splitlines()
                                             if line.startswith('RESP ') and ' trial=' in line]}
result['normal'] = {}
for mode in ['multi', 'single']:
    path = evidence/('medium-accepted-normal-'+mode)
    assert (path/'p1-wrap').read_bytes() == b'abcd'*25+b'\n'
    assert (path/'p1-cancel').read_text().strip() == '130'
    records = [values(line) for line in (path/'p1-heap').read_text().splitlines()
               if line.startswith('Runtime:')]
    assert len(records) == 3 and all(row['remaining'] == 0 for row in records)
    for key in ['heap', 'largest']:
        assert max(r[key] for r in records)-min(r[key] for r in records) < 128
    result['normal'][mode] = records
result['cross_pixels'] = {}
for case in ['initial24', 'append100_paint_each', 'selection', 'resize_reflow']:
    a = (prior/'candidate'/(case+'.pbm')).read_bytes().split(b'\n', 2)[2]
    b = (evidence/'medium-accepted-main'/(case+'.pbm')).read_bytes().split(b'\n', 2)[2]
    differences = sum(bool((a[y*64+x//8] ^ b[y*64+x//8]) & (128 >> (x & 7)))
                      for y in range(41, 305) for x in range(7, 403))
    assert differences == 0, (case, differences)
    result['cross_pixels'][case] = {'pixels': 396*264, 'differences': differences}
(out/'measurements.json').write_text(json.dumps(result, indent=2)+'\n')
for group in ['exposure', 'matched']:
    print(group)
    print('| Case | Count | Before ticks | After ticks | Worst before → after |')
    print('|---|---:|---:|---:|---:|')
    for case, data in result[group].items():
        a, b = data['before'], data['after']
        print(f"| {case} | {a['n']} | {a['median']} ({min(a['ticks'])}–{max(a['ticks'])}) | "
              f"{b['median']} ({min(b['ticks'])}–{max(b['ticks'])}) | {a['worst']} → {b['worst']} |")
print('PASS complete guest records, native-reference pixels, protected holes, models, recovery and memory stability')
