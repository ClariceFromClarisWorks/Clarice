"""Verify official 0.6.0 packaging against the accepted, unchanged 1986 seal."""
from pathlib import Path
import json, sys, hashlib, tarfile, zipfile, struct, binascii, runpy

r = Path.cwd()
sys.path.insert(0, str(r/'scripts'))
import release
s = release.verified(r)
assert s['build'] == 2026111986
assert len(s['commands']) == 50
root = r/'work/release-0.6.0'
kit = root/'kit'
sha = lambda b: hashlib.sha256(b).hexdigest()
with zipfile.ZipFile(kit/'Clarice-0.6.0-2026111986-Installer.zip') as z:
    assert z.testzip() is None
    assert len(z.namelist()) == len(set(z.namelist()))
    files = {n.removeprefix('Clarice 0.6.0/'): z.read(n) for n in z.namelist()}
p = json.loads(files.pop('Package.json'))
assert p['build'] == s['build'] and p['release_version'] == '0.6.0'
assert p['product_commit'] == '137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832'
assert p['seal_identity'] == s['identity']
assert p['files'] == {k: sha(v) for k, v in files.items()}
assert files['Clarice.bin'] == (r/'work/build/Clarice.bin').read_bytes()
assert {k.split('/')[1] for k in files if k.startswith('Utilities/')} == {x['name'] for x in s['commands']}
for x in s['commands']:
    assert sha(files['Utilities/'+x['name']]) == x['sha256'], x['name']
for name in ['netbsd-sort.txt', 'fastpbkdf2-LICENSE.txt', 'vi/LICENSE', 'busybox/LICENSE', 'GPL-2.0.txt']:
    assert 'Licenses/'+name in files
assert files['Licenses/netbsd-sort.txt'] == (r/'licenses/netbsd-sort.txt').read_bytes()
assert files['Licenses/fastpbkdf2-LICENSE.txt'] == (r/'src/commands/remote/vendor/fastpbkdf2/LICENSE').read_bytes()
assert files['Release Notes.txt'] == (r/'RELEASE-NOTES.md').read_text().replace('\n', '\r').encode('mac_roman')
source = kit/p['source_archive']
assert sha(source.read_bytes()) == p['source_sha256']
with tarfile.open(source) as t:
    manifest = json.load(t.extractfile('SOURCE-MANIFEST.json'))
    actual = {}
    for member in t:
        assert member.isfile() and member.name not in actual
        if member.name == 'SOURCE-MANIFEST.json':
            continue
        h = hashlib.sha256()
        with t.extractfile(member) as f:
            for block in iter(lambda: f.read(1048576), b''):
                h.update(block)
        actual[member.name] = h.hexdigest()
    assert manifest['files'] == actual
    assert manifest['product_commit'] == p['product_commit']
    assert manifest['binary_seal_identity'] == s['identity']
    assert json.load(t.extractfile('BUILD-SEAL.json')) == s
    for name in ['RELEASE-NOTES.md', 'THIRD_PARTY.md', 'tests/commands/dispatch-host.py',
                 'tests/release/update-060.py', 'tests/release/verify-060.py']:
        assert t.extractfile(name).read() == (r/name).read_bytes(), name
    assert any(n.startswith('work/runtime-source/Retro68-') for n in actual)
    assert any(n.startswith('work/runtime-source/multiversal-') for n in actual)
with tarfile.open(r/'work/distribution/Clarice-release.tar') as t:
    members = t.getmembers()
    expected = {k: v for k, v in files.items() if k in ['Release', 'Clarice.bin'] or k.startswith('Utilities/')}
    assert len(members) == len(expected) == 52
    assert {m.name: t.extractfile(m).read() for m in members if m.isfile()} == expected
    assert sha((r/'work/distribution/Clarice-release.tar').read_bytes()) == p['updater_ustar_sha256']
wrapped = (root/'native/Clarice-1986-Installer.sit.bin').read_bytes()
assert binascii.crc_hqx(wrapped[:124], 0) == int.from_bytes(wrapped[124:126], 'big')
assert wrapped[65:73] == b'SIT!SITx'
assert wrapped[128:128+int.from_bytes(wrapped[83:87], 'big')] == (root/'native/Clarice-1986-Installer.sit').read_bytes()
ex = root/'extracted/Clarice 1986 Installer'
native = json.loads((ex/'Package.json').read_bytes())
assert native['source_zip_sha256'] == sha((kit/'Clarice-0.6.0-2026111986-Installer.zip').read_bytes())
assert native['source_sha256'] == p['source_sha256']
for name, digest in native['files'].items():
    assert sha((ex/name).read_bytes()) == digest, name
for name, record in native['native_applications'].items():
    b = files[name+'.bin']
    dl, rl = struct.unpack_from('>II', b, 83)
    off = 128+(dl+127)//128*128
    assert ((ex/name).read_bytes() if (ex/name).exists() else b'') == b[128:128+dl]
    ad = (ex/(name+'.rsrc')).read_bytes()
    assert int.from_bytes(ad[:4], 'big') == 0x00051607
    entries = {}
    for i in range(int.from_bytes(ad[24:26], 'big')):
        kind, pos, n = struct.unpack_from('>III', ad, 26+i*12)
        entries[kind] = ad[pos:pos+n]
    assert entries[2] == b[off:off+rl] and entries[9][:8] == b[65:73]
    assert sha(entries[2]) == record['resource_sha256']
ns = {}
exec((r/'tests/terminal-phase2/size.py').read_text().split('result={};objects={}')[0], ns)
_, _, resources = ns['resources'](r/'work/build/Clarice.bin')
assert resources['SIZE:-1'] == bytes.fromhex('5080000c0000000c0000')
report = dict(build=s['build'], product=p['product_commit'], seal=s['identity'],
              managed_utilities=50, source_files=len(actual),
              notices=sum(n.startswith('Licenses/') for n in files),
              source_sha256=p['source_sha256'], updater_sha256=p['updater_ustar_sha256'],
              native_forks_and_finder_exact=True, partition=786432,
              runtime_rebuilt_for_release=False, serial_or_physical_used=False)
(r/'outputs/release-0.6.0/packages.json').write_text(json.dumps(report, indent=2)+'\n')
print('PASS', json.dumps(report))
