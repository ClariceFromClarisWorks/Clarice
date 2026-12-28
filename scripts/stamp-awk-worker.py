"""Bind the opt-in client to the exact resource fork of its paired worker."""
import binascii
from pathlib import Path
import struct

work = Path(__file__).resolve().parents[1] / "work"
folder = work / "awk-helper"
image = bytearray((folder / "Clarice.bin").read_bytes())
assert image[65:73] == b"APPLCAWK"
data, size = struct.unpack_from(">II", image, 83)
assert not data and size > 0
resource = image[128:128 + size]
assert len(resource) == size
image[1:65] = struct.pack("64p", b"AwkWorker")
image[124:126] = struct.pack(">H", binascii.crc_hqx(image[:124], 0))
(folder / "AwkWorker.bin").write_bytes(image)
(folder / "stamp.h").write_text(
    f"#define AW_SIZE {size}L\n#define AW_CRC 0x{binascii.crc32(resource[:16] + resource[128:]):08x}UL\n"
)
