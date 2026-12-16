#!/usr/bin/env python3
"""Pack a big-endian m68000 ELF relocatable object into the CLX1 command ABI."""

from pathlib import Path
import re
import struct

u = lambda b, o: struct.unpack_from(">I", b, o)[0]


def check_target(source_dir, imports, runtime, capabilities):
    """Check against this checkout. Older installations still need clarice check."""
    # clx_import uses binary search, so an unordered table is not a valid target.
    table = (source_dir / "clx-imports.inc").read_bytes()
    exports = re.findall(rb'^CLX_IMPORT\("([^"]+)",', table, re.MULTILINE)
    if not exports or len(exports) != table.count(b"CLX_IMPORT(") or exports != sorted(set(exports)):
        raise ValueError("expected a sorted, unique Core export table in clx-imports.inc")
    missing = sorted(set(imports).difference(exports))
    if missing:
        names = ", ".join(name.decode("ascii", "backslashreplace") for name in missing)
        raise ValueError(f"Core does not export {names}. Link the missing code or adapt the call.")
    if runtime is None:
        return

    loader = (source_dir / "module.inc").read_text()

    def limit(name):
        match = re.search(rf"^#define CLX_{name} ([0-9]+)(?:UL)?$", loader, re.MULTILINE)
        if not match:
            raise ValueError(f"cannot read CLX_{name} from module.inc")
        return int(match[1])

    major, minor = limit("RUNTIME_MAJOR"), limit("RUNTIME_MINOR")
    if runtime[0] != major or runtime[1] > minor:
        raise ValueError(f"required runtime is incompatible with Core {major}.{minor}")
    if capabilities & ~limit("CAPABILITIES"):
        raise ValueError("required runtime capabilities unavailable in this Core")


def pack(source, runtime=None, capabilities=1):
    """Build the image in memory. Each caller checks its target before writing."""
    b = Path(source).read_bytes()
    if b[:7] != b"\x7fELF\x01\x02\x01" or struct.unpack_from(">HH", b, 16) != (1, 4):
        raise ValueError("requires ELF32 big-endian m68k ET_REL")
    if u(b, 36) != 0x1000000:
        raise ValueError("requires baseline m68000 object")
    shoff = u(b, 32)
    shsize, n, strings = struct.unpack_from(">HHH", b, 46)
    if shsize != 40 or shoff + n * 40 > len(b):
        raise ValueError("invalid sections")
    sections = [struct.unpack_from(">10I", b, shoff + i * 40) for i in range(n)]
    image = bytearray()
    offsets = {}
    for i, s in enumerate(sections):
        if not s[2] & 2:
            continue
        if s[1] not in (1, 8):
            raise ValueError("unsupported allocatable section")
        align = max(s[8], 4)
        image.extend(b"\0" * ((-len(image)) % align))
        offsets[i] = len(image)
        data = b"\0" * s[5] if s[1] == 8 else b[s[4] : s[4] + s[5]]
        if len(data) != s[5]:
            raise ValueError("truncated section")
        image.extend(data)
    image.extend(b"\0" * ((-len(image)) % 4))
    imports = []
    relocs = []
    entry = None
    for s in sections:
        if s[1] != 2:
            continue
        strings_section = sections[s[6]]
        names = b[strings_section[4] : strings_section[4] + strings_section[5]]
        symbols = [struct.unpack_from(">IIIBBH", b, o) for o in range(s[4], s[4] + s[5], 16)]
        for sym in symbols:
            name = names[sym[0] :].split(b"\0", 1)[0]
            if name == b"clarice_main" and sym[5] in offsets:
                entry = offsets[sym[5]] + sym[1]
    for r in sections:
        if r[1] not in (4, 9) or r[7] not in offsets:
            continue
        if r[1] != 4:
            raise ValueError("REL without explicit addend unsupported")
        sy = sections[r[6]]
        st = sections[sy[6]]
        names = b[st[4] : st[4] + st[5]]
        for pos in range(r[4], r[4] + r[5], 12):
            place, info, addend = struct.unpack_from(">IIi", b, pos)
            typ = info & 255
            idx = info >> 8
            sym = struct.unpack_from(">IIIBBH", b, sy[4] + idx * 16)
            name = names[sym[0] :].split(b"\0", 1)[0]
            off = offsets[r[7]] + place
            if typ not in (1, 4, 5, 6):
                raise ValueError(f"unsupported relocation {typ}: {name!r}")
            size = {1: 4, 4: 4, 5: 2, 6: 1}[typ]
            if off + size > len(image):
                raise ValueError("relocation outside image")
            if sym[5] == 0:
                if typ != 1 or not name or len(name) > 63:
                    raise ValueError("unsupported external relocation")
                if name not in imports:
                    imports.append(name)
                struct.pack_into(">I", image, off, addend & 0xFFFFFFFF)
                relocs.append((off, 2, imports.index(name)))
            else:
                if sym[5] in offsets:
                    value = offsets[sym[5]] + sym[1] + addend
                elif sym[5] == 0xFFF1:
                    value = sym[1] + addend
                else:
                    raise ValueError("unresolved/common symbol")
                if typ == 1:
                    struct.pack_into(">I", image, off, value & 0xFFFFFFFF)
                    if sym[5] != 0xFFF1:
                        relocs.append((off, 1, value))
                else:
                    value -= off
                    if not -(1 << (size * 8 - 1)) <= value < (1 << (size * 8 - 1)):
                        raise ValueError("PC relative relocation overflow")
                    image[off : off + size] = value.to_bytes(size, "big", signed=True)
    if len(imports) > 128 or len(relocs) > 8192 or len(image) > 262144:
        raise ValueError("command exceeds Core image, relocation or import limits")
    if entry is None or entry >= len(image) or entry & 1:
        raise ValueError("missing/alignment error in clarice_main")
    relocs.sort()
    last = -4
    for off, kind, target in relocs:
        if off & 1 or off < last + 4:
            raise ValueError("overlapping/odd relocation")
        last = off
    payload = (
        bytes(image)
        + b"".join(struct.pack(">III", *r) for r in relocs)
        + b"".join(s.ljust(64, b"\0") for s in imports)
    )
    checksum = 2166136261
    for c in payload:
        checksum = ((checksum ^ c) * 16777619) & 0xFFFFFFFF
    header = struct.pack(
        ">4s7I", b"CLX1", 1, len(image), entry, len(relocs), len(imports), checksum, 0
    )
    if runtime is not None:
        major, minor = runtime
        if (
            not 0 <= major <= 0xFFFFFFFF
            or not 0 <= minor <= 0xFFFFFFFF
            or not 0 <= capabilities <= 0xFFFFFFFF
        ):
            raise ValueError("runtime/capabilities must be unsigned 32-bit values")
        header = struct.pack(
            ">4s10I",
            b"CLX1",
            2,
            len(image),
            entry,
            len(relocs),
            len(imports),
            checksum,
            0,
            major,
            minor,
            capabilities,
        )
        h = 2166136261
        for c in header:
            h = ((h ^ c) * 16777619) & 0xFFFFFFFF
        header += struct.pack(">I", h)
    return header + payload, imports


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source")
    parser.add_argument("output")
    parser.add_argument(
        "--runtime",
        help="required runtime MAJOR.MINOR; emits CLX format 2 (default: legacy format 1)",
    )
    parser.add_argument(
        "--capabilities",
        type=lambda s: int(s, 0),
        default=1,
        help="required capability mask; bit 0 = native-clx1 (default: 1)",
    )
    args = parser.parse_args()
    runtime = None
    if args.runtime:
        try:
            runtime = tuple(int(x) for x in args.runtime.split("."))
            if len(runtime) != 2:
                raise ValueError()
        except ValueError:
            parser.error("--runtime must be MAJOR.MINOR")
    elif args.capabilities != 1:
        parser.error("--capabilities requires --runtime")
    try:
        data, imports = pack(args.source, runtime, args.capabilities)
        check_target(Path(__file__).resolve().parents[1] / "src", imports, runtime, args.capabilities)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
    Path(args.output).write_bytes(data)
    print(f"{args.output}: {len(data)} bytes, imports " + ", ".join(s.decode() for s in imports))
