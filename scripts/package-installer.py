#!/usr/bin/env python3
"""Build and independently read back an uncompressed single-file native installer.

The existing APPL resource fork remains byte-identical. Its previously empty
data fork carries standard USTAR; no custom compression or archive format.
"""
import binascii
import io
import struct
import tarfile


def forks(value):
    data, resource = struct.unpack_from('>II', value, 83)
    start = 128 + ((data + 127) // 128) * 128
    if len(value) != start + ((resource + 127) // 128) * 128:
        raise ValueError('MacBinary fork bounds')
    if binascii.crc_hqx(value[:124], 0) != int.from_bytes(value[124:126], 'big'):
        raise ValueError('MacBinary CRC')
    return value[128:128 + data], value[start:start + resource]


def create(installer, files, target):
    data, resource = forks(installer)
    if data or installer[65:73] != b'APPLCLIN':
        raise ValueError('Expected an unpacked native CLIN installer with empty data fork')
    payload = {name: value for name, value in files.items() if name != 'Install Clarice.bin'}
    required = {'Clarice.bin', 'Recover Clarice.bin', 'Release', 'Start Here.txt', 'Third Party.txt'}
    required.update({"ArchiveWorker.bin", "ArchiveWorker1M.bin", "AwkWorker.bin"})
    if not required <= payload.keys() or not any(n.startswith('Utilities/') for n in payload):
        raise ValueError('Incomplete installer payload')
    directories = set()
    from pathlib import PurePosixPath
    seen = set()
    for name in payload:
        path = PurePosixPath(name)
        if path.is_absolute() or path.as_posix() != name or len(name.encode('mac_roman')) >= 100:
            raise ValueError('Invalid USTAR path: ' + name)
        for part in path.parts:
            encoded = part.encode('mac_roman')
            if part in ('.', '..') or not 1 <= len(encoded) <= 31 or any(b < 32 or b in (58, 127) for b in encoded):
                raise ValueError('Invalid HFS component: ' + name)
        native = name[:-4] if name.endswith('.bin') else name
        if native.casefold() in seen:
            raise ValueError('Duplicate HFS destination: ' + name)
        seen.add(native.casefold())
        directories.update(str(p) for p in path.parents if str(p) != '.')
    if len(payload) + len(directories) > 256:
        raise ValueError('Installer member bound exceeded')
    stream = io.BytesIO()
    with tarfile.open(fileobj=stream, mode='w', format=tarfile.USTAR_FORMAT, encoding='mac_roman') as archive:
        for name in sorted(directories, key=lambda s: (s.count('/'), s)):
            info = tarfile.TarInfo(name + '/')
            info.type = tarfile.DIRTYPE
            info.mode = 0o755
            archive.addfile(info)
        for name, value in sorted(payload.items()):
            info = tarfile.TarInfo(name)
            info.size = len(value)
            info.mode = 0o644
            archive.addfile(info, io.BytesIO(value))
    data = stream.getvalue()
    if len(data) > 16 * 1024 * 1024:
        raise ValueError('Installer data fork exceeds native streaming bound')
    header = bytearray(installer[:128])
    title = b'Install Clarice'
    header[1:65] = bytes(64)
    header[1] = len(title)
    header[2:2 + len(title)] = title
    struct.pack_into('>I', header, 83, len(data))
    # Retro68 applications use the older wrapper. Mark this delivered file as
    # MacBinary II so native II/III decoders, including macarchive, accept it.
    header[122:124] = bytes([129, 129])
    header[124:126] = binascii.crc_hqx(header[:124], 0).to_bytes(2, 'big')
    value = bytes(header) + data + bytes((-len(data)) % 128) + resource + bytes((-len(resource)) % 128)
    target.write_bytes(value)
    decoded, check_resource = forks(target.read_bytes())
    if check_resource != resource:
        raise ValueError('Installer resource fork changed')
    with tarfile.open(fileobj=io.BytesIO(decoded), mode='r:', encoding='mac_roman') as archive:
        members = archive.getmembers()
        regular = [m for m in members if m.isfile()]
        if len(regular) != len(payload) or len(members) != len(payload) + len(directories):
            raise ValueError('Native payload inventory differs')
        for member in regular:
            if archive.extractfile(member).read() != payload[member.name]:
                raise ValueError('Native payload bytes differ: ' + member.name)
    import hashlib
    return dict(file=target.name, bytes=len(value), sha256=hashlib.sha256(value).hexdigest(),
                format='MacBinary II APPL with uncompressed USTAR data fork',
                members=len(members), files=len(payload), data_bytes=len(data),
                resource_fork_identical=True, payload_readback=True)


if __name__ == '__main__':
    import json
    from pathlib import Path
    import release

    root = Path(__file__).resolve().parents[1]
    seal = release.verified(root)
    kit = root / 'work/distribution/kit'
    files = {p.relative_to(kit).as_posix(): p.read_bytes() for p in kit.rglob('*') if p.is_file()}
    import hashlib
    for worker in seal['workers']:
        name = worker['name'] + '.bin'
        if hashlib.sha256(files[name]).hexdigest() != worker['sha256']:
            raise ValueError('Installer worker differs from seal: ' + name)
    files['Recover Clarice.bin'] = (root / 'work/update-helper/ClariceUpdater.bin').read_bytes()
    files['Start Here.txt'] = (
        'Decode the Installer.bin as MacBinary, quit Clarice and open Install Clarice.\r'
        'The complete uncompressed kit is embedded; no StuffIt extraction is required.\r'
        'Keep recovery material off-device. Remove downloads and test assets after acceptance.\r'
    ).encode('mac_roman')
    installer = (root / 'work/install-ux/build/Clarice.bin').read_bytes()
    release.check_core(installer, seal['build'], seal['build_identity'], finder=b'APPLCLIN',
                       helper=files['Recover Clarice.bin'])
    output = root / 'work/distribution' / f'Clarice-{str(seal["build"])[-4:]}-Installer.bin'
    print(json.dumps(create(installer, files, output), indent=2))
