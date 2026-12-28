#!/usr/bin/env python3
"""Stage the offline collection from the core's name/image list; no new format."""

from pathlib import Path
import hashlib
import json
import shutil
import release

root = Path(__file__).resolve().parents[1]
sealed = release.verified(root)
out = root / "work/distribution/kit"
if out.exists():
    shutil.rmtree(out)  # generated kit only; never an installed Macintosh tree
out.mkdir(parents=True, exist_ok=True)
utilities = out / "Utilities"
utilities.mkdir(exist_ok=True)
# verified() already matched each ordered name/image pair against the source.
# bundle() checks the completed directory against the same seal.
manifest = []
for command in sealed["commands"]:
    name, image = command["name"], command["image"]
    data = (root / f"work/build/{image}.clx").read_bytes()
    if data[:4] != b"CLX1":
        raise ValueError(f"invalid command image: {image}.clx")
    (utilities / name).write_bytes(data)
    manifest.append(
        dict(name=name, image=image, bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
    )
shutil.copyfile(root / "work/build/Clarice.bin", out / "Clarice.bin")
for worker in sealed["workers"]:
    name = worker["name"] + ".bin"
    shutil.copyfile(root / "work/archive-worker" / name, out / name)
(out / "Read Me.txt").write_bytes(
    (root / "INSTALL.md")
    .read_text()
    .replace("→", ">")
    .replace("\n", "\r")
    .encode("mac_roman", errors="replace")
)
shutil.copyfile(root / "THIRD_PARTY.md", out / "Third Party.txt")
shutil.copytree(root / "licenses", out / "Licenses", dirs_exist_ok=True)
for name, source in {
    "GPL-2.0.txt": "LICENSE",
    "MacRoman-LICENSE.txt": "src/vendor/macroman-LICENSE.txt",
    "hexdump-Notices.txt": "src/ports/busybox-hexdump/UPSTREAM.md",
    "strings-Notices.txt": "src/ports/busybox-strings/UPSTREAM.md",
    "sbase-LICENSE.txt": "src/vendor/sbase/LICENSE",
    "musl-COPYRIGHT.txt": "src/vendor/musl-regex/COPYRIGHT",
    "awk-LICENSE.txt": "src/vendor/awk/LICENSE",
    "mrsh-LICENSE.txt": "src/vendor/mrsh/LICENSE",
    "ekermit-COPYING.txt": "src/ports/ekermit/upstream/COPYING",
    "libtelnet-COPYING.txt": "src/commands/vendor/libtelnet/COPYING",
    "libtelnet-AUTHORS.txt": "src/commands/vendor/libtelnet/AUTHORS",
    "fastpbkdf2-LICENSE.txt": "src/commands/remote/vendor/fastpbkdf2/LICENSE",
    "MacExtract-LICENSE.txt": "src/vendor/macextract/LICENSE",
    "MacExtract-NOTICE.txt": "src/vendor/macextract/NOTICE",
    "MacExtract-zlib.txt": "src/vendor/macextract/third_party/zlib/LICENSE",
    "MacArchive-Notices.txt": "work/macarchive/package/NOTICES.txt",
    "pico-LICENSE.txt": "src/commands/vendor/picohttpparser/LICENSE",
    "mactcp-LICENSE.txt": "src/commands/vendor/mactcp/LICENSE",
}.items():
    shutil.copyfile(root / source, out / "Licenses" / name)
(out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
print(f"Staged core and {len(manifest)} external commands in {out}")

print(release.bundle(root, out))
