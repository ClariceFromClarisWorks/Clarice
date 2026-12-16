"""Embed the updater and its on-demand recovery helper as separate resources."""

from pathlib import Path

root = Path(__file__).resolve().parents[1]


def resource(kind, data):
    return (
        f"data '{kind}' (128, purgeable) {{\n"
        + "\n".join(' $"' + data[i : i + 32].hex() + '"' for i in range(0, len(data), 32))
        + "\n};\n"
    )


updater = (root / "work/update-command/clarice.clx").read_bytes()
helper = (root / "work/update-helper/ClariceUpdater.bin").read_bytes()
assert updater[:4] == b"CLX1" and helper[65:73] == b"APPLCLUP"
(root / "work/update-command/SelfUpdateData.r").write_text(
    resource("CLXU", updater) + resource("CLXH", helper)
)
