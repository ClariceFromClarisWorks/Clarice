#!/usr/bin/env python3
"""Coherent release build provenance and deterministic, single-download USTAR kit.
Host-only: no hashes or caches added to the idle Macintosh runtime.
"""

import argparse
import binascii
import hashlib
import io
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import uuid

ROOT = Path(__file__).resolve().parents[1]


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def entries(root):
    """Read the ordered CLARICE_COMMAND list. Names are unique, images may be shared."""
    path = root / "src/standard-commands.inc"
    source = path.read_text(encoding="utf-8-sig")

    def invalid(offset, reason):
        line = source.count("\n", 0, offset) + 1
        raise ValueError(f"{path}:{line}: {reason}")

    # C splices lines before removing comments. Keep this inventory declarative
    # so neither a continuation nor a directive can hide records from one reader.
    splice = re.search(r"(?:\\|\?\?/)[ \t\v\f]*\n", source)
    if splice:
        invalid(splice.start(), "line continuations are not supported")

    # Replace comments with whitespace, preserving line numbers for diagnostics.
    text = re.sub(
        r"//[^\n]*|/\*.*?\*/",
        lambda m: re.sub(r"[^\n]", " ", m[0]),
        source,
        flags=re.DOTALL,
    )
    # command_paths_for limits installed names to 20 bytes.
    record = re.compile(
        r'CLARICE_COMMAND\s*\(\s*"([a-z0-9_-]{1,20})"\s*,\s*"([a-z0-9_-]+)"\s*\)',
        re.ASCII,
    )
    pairs = []
    names = set()
    position = 0
    while position < len(text):
        if text[position] in " \t\n\v\f":
            position += 1
            continue
        match = record.match(text, position)
        if not match:
            invalid(position, 'expected CLARICE_COMMAND("name", "image")')
        name, image = match.groups()
        if name in names:
            invalid(position, f"duplicate command {name!r}")
        names.add(name)
        pairs.append((name, image))
        position = match.end()
    if not pairs:
        invalid(0, "empty standard command inventory")
    return pairs


def inputs(root):
    h = hashlib.sha256()
    for folder in ("src", "scripts", "assets"):
        for p in sorted((root / folder).rglob("*")):
            if p.is_file() and "__pycache__" not in p.parts:
                h.update(str(p.relative_to(root)).encode() + b"\0")
                h.update(p.read_bytes())
    for name in ("THIRD_PARTY.md", "LICENSING-DECISIONS.md"):
        h.update(name.encode() + b"\0")
        h.update((root / name).read_bytes())
    return h.hexdigest()


def build_number(root):
    return build_identity(root)["build"]


def build_identity(root):
    """Read the one C/Rez identity source; a development version is unassigned."""
    header = (root / "src/update/version.h").read_text()

    def macro(name, pattern):
        values = re.findall(r"^#define " + name + r" (" + pattern + r")$", header, re.M)
        if len(values) != 1:
            raise ValueError("missing, duplicate or invalid identity macro: " + name)
        return values[0]

    build = int(macro("CLARICE_UPDATE_BUILD", r"[0-9]+"))
    public_build = int(macro("CLARICE_LATEST_PUBLIC_BUILD", r"[0-9]+"))
    is_release = int(macro("CLARICE_IS_RELEASE", r"[01]"))
    version = macro("CLARICE_PUBLIC_VERSION", r'"[^"\\]*"')[1:-1]
    latest = macro("CLARICE_LATEST_PUBLIC_VERSION", r'"[^"\\]*"')[1:-1]
    semantic = r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)"
    if not 0 < public_build <= build <= 0x7FFFFFFF:
        raise ValueError("invalid current/latest-public build order")
    if not re.fullmatch(semantic, latest) or len(latest) > 31:
        raise ValueError("invalid latest published semantic version")
    if bool(version) != bool(is_release):
        raise ValueError("development version must be empty; release version must be assigned")
    if is_release and (not re.fullmatch(semantic, version) or len(version) > 31):
        raise ValueError("invalid release semantic version")
    if is_release and public_build == build and version != latest:
        raise ValueError("same published build has a different semantic version")
    if (
        is_release
        and public_build < build
        and tuple(map(int, version.split("."))) <= tuple(map(int, latest.split(".")))
    ):
        raise ValueError("a newer release build must advance the published semantic version")
    return dict(
        build=build,
        classification="release" if is_release else "development",
        public_version=version or None,
        latest_public_version=latest,
        latest_public_build=public_build,
    )


def official_version(root, expected=None):
    """Packaging may assert an identity, but may never choose a second one."""
    identity = build_identity(root)
    if identity["classification"] != "release":
        raise ValueError("official packaging requires a centrally assigned release identity")
    version = identity["public_version"]
    if expected is not None and expected != version:
        raise ValueError("package version differs from src/update/version.h")
    return version


def identity_resource(identity):
    values = [identity["public_version"] or "", identity["latest_public_version"]]
    return struct.pack(
        ">HBBII",
        1,
        identity["classification"] == "release",
        0,
        identity["build"],
        identity["latest_public_build"],
    ) + b"".join(bytes([len(value)]) + value.encode("ascii") for value in values)


def about_metadata(root):
    subprocess.run([sys.executable, str(root / "scripts/build-about.py"), "--check"], check=True)
    return json.loads((root / "work/about/credits.json").read_text())


def save(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".writing")
    tmp.write_text(json.dumps(data, indent=2) + "\n")
    tmp.replace(path)


WORKERS = {"ArchiveWorker": b"CaM5", "ArchiveWorker1M": b"CaM1", "AwkWorker": b"CAWK"}


def archive_workers(root):
    """Seal native applications as installer components, outside the CLX inventory."""
    records = []
    for name, creator in WORKERS.items():
        path = root / "work/archive-worker" / (name + ".bin")
        raw = path.read_bytes()
        data, size = struct.unpack_from(">II", raw, 83)
        if (
            path.is_symlink()
            or raw[65:73] != b"APPL" + creator
            or raw[2:2 + raw[1]] != name.encode("ascii")
            or data
            or size < 256
            or len(raw) != 128 + ((size + 127) // 128) * 128
            or binascii.crc_hqx(raw[:124], 0) != int.from_bytes(raw[124:126], "big")
        ):
            raise ValueError("invalid ArchiveWorker application: " + name)
        resource = raw[128:128 + size]
        records.append(dict(name=name, bytes=len(raw), sha256=hashlib.sha256(raw).hexdigest(),
                            resource=size, crc=binascii.crc32(resource[:16] + resource[128:])))
    return records


def begin(root):
    # Move, never erase, the prior build. Failure cannot expose its outputs as
    # products of this invocation. Also invalidates any previously sealed kit.
    identity = build_identity(root)
    about = about_metadata(root)
    state = root / "work/release"
    state.mkdir(parents=True, exist_ok=True)
    (state / "sealed.json").unlink(missing_ok=True)
    session = uuid.uuid4().hex
    build = root / "work/build"
    if build.exists():
        build.rename(root / "work" / ("build-before-" + session))
    build.mkdir()
    save(
        state / "session.json",
        dict(
            session=session,
            build=identity["build"],
            build_identity=identity,
            about=about,
            inputs=inputs(root),
        ),
    )


def check_core(data, build, identity=None, *, finder=b"APPLCLRC", helper=None):
    if len(data) < 128 or data[65:73] != finder:
        raise ValueError("not a Clarice MacBinary application")
    if binascii.crc_hqx(data[:124], 0) != int.from_bytes(data[124:126], "big"):
        raise ValueError("MacBinary header checksum")
    d, r = struct.unpack_from(">II", data, 83)
    off = 128 + ((d + 127) // 128) * 128
    if not r or len(data) != off + ((r + 127) // 128) * 128:
        raise ValueError("MacBinary fork lengths")
    resource = data[off : off + r]
    if len(resource) < 16:
        raise ValueError("missing resource map")
    rd, rm, dl, ml = struct.unpack_from(">4I", resource)
    if rd + dl > r or rm + ml > r or ml < 30:
        raise ValueError("resource bounds")
    types = rm + struct.unpack_from(">H", resource, rm + 24)[0]
    if types + 2 > rm + ml:
        raise ValueError("resource types bounds")
    count = struct.unpack_from(">H", resource, types)[0] + 1
    if types + 2 + count * 8 > rm + ml:
        raise ValueError("resource type table bounds")
    stamp = None
    display_identity = None
    updater = None
    bundled_helper = None
    code = False
    for i in range(count):
        pos = types + 2 + i * 8
        kind = resource[pos : pos + 4]
        n, refs = struct.unpack_from(">HH", resource, pos + 4)
        refs += types
        if refs + (n + 1) * 12 > rm + ml:
            raise ValueError("resource references bounds")
        for j in range(n + 1):
            ref = refs + j * 12
            ident = struct.unpack_from(">h", resource, ref)[0]
            offset = rd + int.from_bytes(resource[ref + 5 : ref + 8], "big")
            if offset + 4 > rd + dl:
                raise ValueError("resource data bounds")
            length = struct.unpack_from(">I", resource, offset)[0]
            if offset + 4 + length > rd + dl:
                raise ValueError("resource length bounds")
            if kind == b"CODE" and ident == 0:
                code = True
            if kind == b"CLXU" and ident == 128:
                updater = resource[offset + 4 : offset + 4 + length]
            if kind == b"CLXH" and ident == 128:
                if bundled_helper is not None:
                    raise ValueError("duplicate recovery helper resource")
                bundled_helper = resource[offset + 4 : offset + 4 + length]
            if kind == b"CLUP" and ident == 128:
                stamp = resource[offset + 4 : offset + 4 + length]
            if kind == b"CLID" and ident == 128:
                if display_identity is not None:
                    raise ValueError("duplicate Core display identity resource")
                display_identity = resource[offset + 4 : offset + 4 + length]
    if not code or stamp != struct.pack(">4sI4H", b"CLU1", build, 0x600, 1, 1, 2):
        raise ValueError("Core build/compatibility stamp does not match release")
    if identity is not None and display_identity != identity_resource(identity):
        raise ValueError("Core C/Rez display identity does not match central metadata")
    if helper is not None and bundled_helper != helper:
        raise ValueError("Core recovery helper differs from the built MacBinary")
    return updater


def seal(root):
    state = root / "work/release"
    (state / "sealed.json").unlink(missing_ok=True)
    session = json.loads((state / "session.json").read_text())
    if (
        session["inputs"] != inputs(root)
        or session["build"] != build_number(root)
        or session["build_identity"] != build_identity(root)
        or session["about"] != about_metadata(root)
    ):
        raise ValueError("source changed during build; restart the complete build")
    inventory = entries(root)
    paths = [root / "work/build" / f"{image}.clx" for image in sorted({i for _, i in inventory})]
    for p in paths:
        if not p.is_file() or p.is_symlink():
            raise ValueError(f"missing command build: {p.name}")
    updater = root / "work/update-command/clarice.clx"
    core = root / "work/build/Clarice.bin"
    if (
        check_core(
            core.read_bytes(),
            session["build"],
            session["build_identity"],
            helper=(root / "work/update-helper/ClariceUpdater.bin").read_bytes(),
        )
        != updater.read_bytes()
    ):
        raise ValueError("Core bundled updater does not match validated build")
    records = [
        dict(
            name=name,
            image=image,
            bytes=(root / f"work/build/{image}.clx").stat().st_size,
            sha256=digest(root / f"work/build/{image}.clx"),
            crc32=f"{binascii.crc32((root / f'work/build/{image}.clx').read_bytes()):08x}",
        )
        for name, image in inventory
    ]
    release = dict(
        format=1,
        build=session["build"],
        build_identity=session["build_identity"],
        about=session["about"],
        session=session["session"],
        inputs=session["inputs"],
        core=dict(
            bytes=core.stat().st_size,
            sha256=digest(core),
            crc32=f"{binascii.crc32(core.read_bytes()):08x}",
        ),
        commands=records,
        workers=archive_workers(root),
    )
    release["identity"] = hashlib.sha256(json.dumps(release, sort_keys=True).encode()).hexdigest()
    save(state / "sealed.json", release)
    return release


def verified(root):
    release = json.loads((root / "work/release/sealed.json").read_text())
    identity = release.pop("identity")
    if hashlib.sha256(json.dumps(release, sort_keys=True).encode()).hexdigest() != identity:
        raise ValueError("release manifest identity mismatch")
    release["identity"] = identity
    if (
        release["inputs"] != inputs(root)
        or release["build"] != build_number(root)
        or release["build_identity"] != build_identity(root)
        or release["about"] != about_metadata(root)
    ):
        raise ValueError("source/build changed since complete build")
    if release.get("workers") != archive_workers(root):
        raise ValueError("ArchiveWorker seal mismatch")
    if [(x["name"], x["image"]) for x in release["commands"]] != entries(root):
        raise ValueError("incomplete command inventory")
    for path, rec in [(root / "work/build/Clarice.bin", release["core"])] + [
        (root / f"work/build/{x['image']}.clx", x) for x in release["commands"]
    ]:
        if (
            path.is_symlink()
            or path.stat().st_size != rec["bytes"]
            or digest(path) != rec["sha256"]
        ):
            raise ValueError(f"missing, replaced or stale build output: {path.name}")
    return release


def installer_stamp(root):
    """Generate the installer-only native fork identity from a verified seal."""
    release = verified(root)
    core = (root / "work/build/Clarice.bin").read_bytes()
    if hashlib.sha256(core).hexdigest() != release["core"]["sha256"]:
        raise ValueError("Core changed while generating installer identity")
    data_size, resource_size = struct.unpack_from(">II", core, 83)
    resource_offset = 128 + ((data_size + 127) // 128) * 128
    data = core[128 : 128 + data_size]
    resource = core[resource_offset : resource_offset + resource_size]
    # Keep the same native resource-fork scope as update/fork-crc.h.
    fields = dict(
        build=release["build"],
        workers_size=sum(worker["resource"] for worker in release["workers"]),
        tools_size=sum(tool["bytes"] for tool in release["commands"]),
        data_size=data_size,
        resource_size=resource_size,
        data_crc=binascii.crc32(data),
        resource_crc=binascii.crc32(resource[:16] + resource[128:]),
    )
    output = root / "work/install-ux/offline-core-stamp.h"
    output.parent.mkdir(parents=True, exist_ok=True)
    text = "/* Generated from the verified Core seal. */\n" + "".join(
        f"static const uint32_t offline_core_{name} = {value}UL;\n"
        for name, value in fields.items()
    )
    # Keep each worker's name, creator and fork checks in the same verified
    # order. The installer uses one index for dispatch, repair and rollback.
    names = [worker["name"] for worker in release["workers"]]
    creators = [WORKERS[name].decode("ascii") for name in names]
    text += f"enum {{ OFFLINE_WORKERS = {len(names)} }};\n"
    for label, fields in (("workers_names", names), ("creators", creators)):
        values = ", ".join(json.dumps(field) for field in fields)
        text += f"static const char *const offline_{label}[] = {{{values}}};\n"
    for key in ("resource", "crc"):
        values = ", ".join(f"{worker[key]}UL" for worker in release["workers"])
        text += f"static const uint32_t offline_worker_{key}[] = {{{values}}};\n"
    if not output.exists() or output.read_text() != text:
        temporary = output.with_suffix(".writing")
        temporary.write_text(text)
        temporary.replace(output)


def bundle(root, kit):
    release = verified(root)
    expected = {x["name"] for x in release["commands"]}
    if {p.name for p in (kit / "Utilities").iterdir()} != expected:
        raise ValueError("kit contains missing or unexpected commands")
    for path, rec in [(kit / "Clarice.bin", release["core"])] + [
        (kit / "Utilities" / x["name"], x) for x in release["commands"]
    ]:
        if path.is_symlink() or digest(path) != rec["sha256"]:
            raise ValueError(f"kit differs from sealed build: {path.name}")
    save(kit / "release.json", release)
    # Small endian-independent manifest for native streaming installation.
    manifest = bytearray(
        struct.pack(
            ">8sII32sII",
            b"CLREL001",
            release["build"],
            len(release["commands"]),
            bytes.fromhex(release["identity"]),
            release["core"]["bytes"],
            int(release["core"]["crc32"], 16),
        )
    )
    for item in release["commands"]:
        manifest.extend(
            struct.pack(">24sII", item["name"].encode(), item["bytes"], int(item["crc32"], 16))
        )
    manifest.extend(struct.pack(">I", binascii.crc32(manifest)))
    (kit / "Release").write_bytes(manifest)
    target = kit.parent / "Clarice-release.tar"
    temporary = target.with_suffix(".writing")
    # Plain USTAR: no decompressor cost on 68000; only approved regular paths.
    with tarfile.open(temporary, "w", format=tarfile.USTAR_FORMAT) as archive:
        for p in [kit / "Release", kit / "Clarice.bin"] + [
            kit / "Utilities" / x["name"] for x in release["commands"]
        ]:
            data = p.read_bytes()
            info = tarfile.TarInfo(p.relative_to(kit).as_posix())
            info.size = len(data)
            info.mode = 0o644
            archive.addfile(info, io.BytesIO(data))
    temporary.replace(target)
    return target


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["begin", "seal", "check", "bundle", "installer-stamp"])
    a = parser.parse_args()
    try:
        if a.action == "begin":
            begin(ROOT)
        elif a.action == "seal":
            seal(ROOT)
        elif a.action == "check":
            verified(ROOT)
        elif a.action == "installer-stamp":
            installer_stamp(ROOT)
        else:
            print(bundle(ROOT, ROOT / "work/distribution/kit"))
    except (ValueError, OSError, KeyError, subprocess.CalledProcessError) as e:
        parser.exit(1, f"Release consistency: {e}\n")
