"""Package pre-encoded resources. Pixel encoding is handled by rimage."""
from pathlib import Path
from struct import pack, unpack_from
import json
import re
import sys

resources = Path(sys.argv[1])
icons = resources / "Icons"
icons.mkdir(exist_ok=True)
for source in Path("macos/Icons").glob("*.svg"):
    # Strip design-tool metadata, XML comments, and redundant whitespace.
    svg = re.sub(r'<!--.*?-->', "", source.read_text(), flags=re.S)
    svg = re.sub(r' data-(?:color|stroke)="[^"]*"', "", svg)
    svg = re.sub(r'>\s+<', "><", svg)
    svg = re.sub(r'\s{2,}', " ", svg)
    (icons / source.name).write_text(svg.strip())
(icons / "NOTICE.txt").write_bytes(Path("macos/Icons/NOTICE.txt").read_bytes())

# Keep only the Lottie keyframes used by the native Core Animation renderer.
motion = Path("Design/Motion/Cloudy-Refresh.json")
data = json.loads(motion.read_text())
layers = []
for layer in data["layers"]:
    props = "so" if layer["nm"] == "Synced" else "sor"
    tracks = {prop: layer["ks"][prop] for prop in props}
    layers.append(dict(nm=layer["nm"], op=layer["op"], ks=tracks))
(resources / motion.name).write_text(json.dumps(dict(fr=data["fr"], layers=layers),
                                                  separators=(",", ":")))

# iconutil re-encodes indexed PNGs in true color. Keep its native ARGB and
# metadata entries and insert the smaller PNGs directly in their ICNS slots.
if len(sys.argv) == 3:
    pngs = Path(sys.argv[2])
    icns = resources / "Cloudy.icns"
    original = icns.read_bytes()
    assert original[:4] == b"icns" and len(original) == unpack_from(">I", original, 4)[0]
    by_size = {}
    for path in pngs.glob("icon_*.png"):
        png = path.read_bytes()
        assert png.startswith(b"\x89PNG\r\n\x1a\n")
        size = unpack_from(">II", png, 16)
        if size not in by_size or len(png) < len(by_size[size]):
            by_size[size] = png
    offset, entries = 8, []
    while offset < len(original):
        tag, size = unpack_from(">4sI", original, offset)
        assert 8 <= size <= len(original) - offset
        blob = original[offset + 8:offset + size]
        if blob.startswith(b"\x89PNG"):
            pixels = unpack_from(">II", blob, 16)
            blob = min(blob, by_size[pixels], key=len)
        entries.append(pack(">4sI", tag, 8 + len(blob)) + blob)
        offset += size
    body = b"".join(entries)
    icns.write_bytes(pack(">4sI", b"icns", len(body) + 8) + body)
