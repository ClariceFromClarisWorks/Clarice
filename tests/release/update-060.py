"""Release compatibility only: clone stopped images; never touch hardware/media."""
from pathlib import Path
import argparse, subprocess, runpy, sys, time, json, struct, hashlib, re

p = argparse.ArgumentParser()
p.add_argument('baseline', choices=['v051', 'dev1986'])
p.add_argument('--label', default='')
a = p.parse_args()
r = Path.cwd()
main = r.parent / 'Clarice-Main-SelfUpdate-Merge'
dev = r.parent / 'Clarice-Dev-1986'
label = a.label or a.baseline
assert re.fullmatch('[a-z0-9-]+', label)
d = r / 'work/release-0.6.0' / ('update-' + label)
out = r / 'outputs/release-0.6.0' / ('update-' + label)
d.mkdir(parents=True, exist_ok=False)
out.mkdir(parents=True, exist_ok=False)
sys.path.insert(0, str(r / 'scripts'))
import release, repository
s = release.verified(r)
repo = dev / 'work/development-1986/distribution/repository'
index, rows = repository.verified_repository(repo)
hfs = runpy.run_path('tests/terminal-phase2/media.py')['hfs']
seed = (main / 'work/vi-standard-1979/fresh-installed.hda' if a.baseline == 'v051'
        else dev / 'work/development-1986/update-snow/system.hda')
for source, name in [(seed, 'system.hda'),
                     (main / 'work/managed-1983/newB.hda', 'other.hda')]:
    subprocess.run(['cp', '-c', str(source), str(d / name)], check=True)
local = '/src/' + str(d.relative_to(r)) + '/'
base = ':System Folder:Clarice Data:'
hfs(d / 'system.hda', [f'hcopy -m :Clarice {local}before-Core.bin',
                       f'hcopy -r "{base}etc:clarice:installed.catalog" {local}before-catalog'])
before = (d / 'before-Core.bin').read_bytes()
if a.baseline == 'v051':
    import zipfile
    with zipfile.ZipFile(main/'work/release-0.5.1-1979-final/assets/Clarice-0.5.1-2026111979-Installer.zip') as z:
        expected = z.read('Clarice 0.5.1/Clarice.bin')
else:
    expected = (r/'work/build/Clarice.bin').read_bytes()
def forks(b):
    dl, rl = struct.unpack_from('>II', b, 83)
    off = 128 + (dl + 127) // 128 * 128
    rs = b[off:off + rl]
    return b[65:73], b[128:128 + dl], rs[:16] + rs[128:]
assert forks(before) == forks(expected), 'Seed does not contain the claimed baseline'
assert ('2026111979' if a.baseline == 'v051' else '2026111986') in (d / 'before-catalog').read_text()
localrepo = d / 'repository'
subprocess.run(['cp', '-cR', str(repo), str(localrepo)], check=True)
hfs(d / 'other.hda', ['hmkdir :Repository'] + [
    f'hcopy -r {local}repository/{f.name} :Repository:{f.name}' for f in localrepo.iterdir()])
script = '''if test -f /tmp/release-start; then
clarice update --check --source /mnt/Perf/Repository/index.txt >/tmp/release-check 2>&1
echo $? >/tmp/release-checkrc
for name in NAMES; do appinstall check /bin/$name; echo CHECK-$name:$?; done >/tmp/release-tools 2>&1
printf 'alpha alpha\\n' | sed 's/alpha/Z/2' >/tmp/release-sed
printf 'a b\\n' | cat | tr a-z A-Z >/tmp/release-pipeline
prefs >/tmp/release-prefs
status runtime >/tmp/release-runtime
free -b >/tmp/release-memory
echo release-060-finished >/tmp/release-end
else
echo started >/tmp/release-start
clarice update -y --source /mnt/Perf/Repository/index.txt >/tmp/release-update 2>&1
echo $? >/tmp/release-updaterc
sh /tmp/release-job
fi
'''.replace('NAMES', ' '.join(x['name'] for x in s['commands']))
(d / 'script').write_text(script)
(d / 'profile').write_text('sh /tmp/release-job\n')
hfs(d / 'system.hda', [f'hcopy -r {local}profile "{base}etc:profile"',
                       f'hcopy -r {local}script "{base}tmp:release-job"'])
exe = main / 'work/managed-1983/net'
rom = '/Users/williamprestwich/Desktop/Hardware ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM'
g = subprocess.Popen([str(exe), rom, str(d/'system.hda'), str(d/'other.hda')],
                     stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
                     stderr=(d/'snow.log').open('w'))
def send(line):
    g.stdin.write(line+'\n'); g.stdin.flush()
    answer = g.stdout.readline().strip()
    assert answer == 'ok' or line == 'quit', (line, answer)
try:
    time.sleep(4)
    send('speed video')
    if a.baseline == 'v051':
        # The historical icon view has Saved Clarice at the newer fixture's
        # launch coordinate. Use the verified name-sorted root listing instead.
        send('move 136 10'); send('hold'); time.sleep(.7)
        send('move 156 59'); time.sleep(.5); send('release'); time.sleep(1)
        send('click 50 122 1'); time.sleep(.5)
    else:
        send('click 365 107 1'); time.sleep(.5)
    send('frame '+str(out/'baseline-selection.ppm'))
    for line in ['down 55', 'down 31', 'up 31', 'up 55']:
        send(line)
    time.sleep(2)
    send('frame '+str(out/'launched.ppm'))
    send('speed fast')
    deadline = time.monotonic() + 360
    while b'release-060-finished\n' not in (d/'system.hda').read_bytes():
        assert time.monotonic() < deadline, 'Update completion timeout'
        assert g.poll() is None, 'Snow exited'
        time.sleep(.5)
    send('frame '+str(out/'finished.ppm'))
    for line in ['speed video', 'down 55', 'down 12', 'up 12', 'up 55']:
        send(line)
    time.sleep(2)
finally:
    if g.poll() is None:
        send('quit'); g.wait(timeout=8)
names = ['release-check', 'release-checkrc', 'release-tools', 'release-sed',
         'release-pipeline', 'release-prefs', 'release-runtime', 'release-memory', 'release-update']
hfs(d/'system.hda', [f'hcopy -r "{base}tmp:{n}" /src/{out.relative_to(r)}/{n}' for n in names] +
    [f'hcopy -r "{base}etc:clarice:installed.catalog" {local}after-catalog',
     f'hcopy -m :Clarice {local}after-Core.bin'] +
    [f'hcopy -r "{base}bin:{x["name"]}" {local}{x["name"]}' for x in s['commands']])
assert (out/'release-checkrc').read_text() == '0\n'
checks = re.findall(r'CHECK-([^:]+):([0-9]+)', (out/'release-tools').read_text())
assert len(checks) == 50 and all(code == '0' for _, code in checks)
assert (out/'release-sed').read_bytes() == b'alpha Z\n'
assert (out/'release-pipeline').read_bytes() == b'A B\n'
assert 'remaining=0' in (out/'release-runtime').read_text()
assert forks((d/'after-Core.bin').read_bytes()) == forks((r/'work/build/Clarice.bin').read_bytes())
for x in s['commands']:
    assert hashlib.sha256((d/x['name']).read_bytes()).hexdigest() == x['sha256'], x['name']
latest = {}
for row in (d/'after-catalog').read_text().splitlines()[1:]:
    latest[tuple(row.split('\t')[:2])] = row
assert set(latest.values()) == {'\t'.join(row.split('\t')[:5]) for row, _, _ in rows}
assert (d/'before-catalog').read_text() in (d/'after-catalog').read_text(), 'Old journal history lost'
report = dict(baseline=a.baseline, build=s['build'], seed_verified_against_accepted_forks=True,
              managed_payloads_exact=50, core_forks_and_finder_exact=True,
              installed_journal_history_preserved=True, post_check=0,
              command_allocations_remaining=0, physical_hardware=False,
              route='mounted repository; native helper/relaunch for old build, current-generation no-op')
(out/'verification.json').write_text(json.dumps(report, indent=2)+'\n')
print('PASS', json.dumps(report), flush=True)
