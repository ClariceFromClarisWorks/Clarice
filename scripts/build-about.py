#!/usr/bin/env python3
"""Generate small native About credits from the maintained attribution inventory."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import textwrap

import release

ROOT = Path(__file__).resolve().parents[1]
GROUPS = {
    "In the installer kit": "Included software and runtimes",
    "Build-only tools": "Build-only tools",
}
LINE_WIDTH = 44


def credits(root):
    """Each inventory row owns its display annotation; no licence-name guessing."""
    records = []
    group = None
    seen = set()
    groups_seen = set()
    for number, line in enumerate((root / "THIRD_PARTY.md").read_text().splitlines(), 1):
        if line.startswith("## "):
            group = line[3:]
        if not line.startswith("|"):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if cells[0] in ("Component", "---"):
            if cells[0] == "Component" and cells != [
                "Component",
                "Attribution and terms",
                "About credit",
            ]:
                raise ValueError("attribution table lacks the About credit column")
            continue
        if group not in GROUPS or len(cells) != 3 or not all(cells):
            raise ValueError(f"incomplete About disposition at THIRD_PARTY.md:{number}")
        component, attribution, display = cells
        if component in seen:
            raise ValueError("duplicate About component: " + component)
        if any(ord(char) < 32 or ord(char) > 126 for char in display):
            raise ValueError("About display annotations must be plain ASCII: " + component)
        if any(not part.strip() for part in display.split(";")):
            raise ValueError("empty About credit segment: " + component)
        seen.add(component)
        groups_seen.add(group)
        records.append(dict(component=component, group=group, display=display))
    if groups_seen != set(GROUPS):
        raise ValueError("missing included/build-only attribution group")
    return records


def products(root):
    identity = release.build_identity(root)
    records = credits(root)
    lines = ["Clarice", "Original Macintosh development", "ClariceFromClarisWorks", ""]
    current_group = None
    for record in records:
        if record["group"] != current_group:
            current_group = record["group"]
            lines.extend([GROUPS[current_group], ""])
        for segment in record["display"].split(";"):
            wrapped = textwrap.wrap(
                segment.strip(), LINE_WIDTH, break_long_words=False, break_on_hyphens=False
            )
            if any(len(line) > LINE_WIDTH for line in wrapped):
                raise ValueError("About word exceeds native display width: " + record["component"])
            lines.extend(wrapped)
        lines.append("")
    lines.extend(
        ["Full notices accompany the distribution.", "No upstream endorsement is implied."]
    )
    # Keep community thanks separate from the inventory of shipped components.
    lines.extend(
        [
            "",
            "With thanks to the Snow team",
            "Thomas W. (twvd) and everyone who helps",
            "build the Snow Macintosh emulator.",
            "",
            "ZuluSCSI",
            "Rabbit Hole Computing, Alex Perez,",
            "Petteri Aimonen, John Morio Sakaguchi",
            "and all ZuluSCSI contributors",
            "",
            "Our community owes you a great deal",
            "for the engineering and care you put",
            "into keeping these machines running.",
            "",
            "The truth is often eclipsed,",
            "never extinguished.",
        ]
    )
    if any(len(line) > LINE_WIDTH for line in lines):
        raise ValueError("About line exceeds native display width")
    if len(lines) > 240 or sum(len(line) + 1 for line in lines) > 8192:
        raise ValueError("About credits exceed the bounded native string table")
    header = (
        "/* Generated from THIRD_PARTY.md; do not edit. */\n"
        "#ifndef CLARICE_ABOUT_CREDITS_H\n#define CLARICE_ABOUT_CREDITS_H\n"
        "static const char *const about_credit_lines[] = {\n"
    )
    header += "".join("    " + json.dumps(line) + ",\n" for line in lines)
    header += (
        "};\nenum { ABOUT_CREDIT_LINE_COUNT = sizeof about_credit_lines / "
        "sizeof about_credit_lines[0] };\n#endif\n"
    )
    metadata = dict(
        format=1,
        build_identity=identity,
        attribution_source="THIRD_PARTY.md",
        attribution_sha256=release.digest(root / "THIRD_PARTY.md"),
        licensing_sha256=release.digest(root / "LICENSING-DECISIONS.md"),
        header_sha256=hashlib.sha256(header.encode()).hexdigest(),
        components=records,
        lines=len(lines),
        string_bytes=sum(len(line) + 1 for line in lines),
        max_line=LINE_WIDTH,
    )
    return header, json.dumps(metadata, indent=2) + "\n"


def generate(root, check=False):
    # The selected editable portrait is a build input, never decoded by the SE.
    subprocess.run(
        [sys.executable, str(root / "scripts/pack-about-portrait.py"), "--check"], check=True
    )
    header, metadata = products(root)
    output = root / "work/about"
    for name, expected in (("credits.h", header), ("credits.json", metadata)):
        path = output / name
        if check:
            if not path.is_file() or path.read_text() != expected:
                raise ValueError("missing or stale generated About input: " + str(path))
        else:
            output.mkdir(parents=True, exist_ok=True)
            if not path.exists() or path.read_text() != expected:
                path.write_text(expected)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    try:
        generate(ROOT, args.check)
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"About build inputs: {error}\n")
