"""Upgrade only magic assets in a built 2.0.3 package. No game directory access."""

import math
from pathlib import Path
import sys
import struct
from zipfile import ZipFile, ZIP_DEFLATED

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools/magic_fx"))
from materials import textures
from mesh import model
from verify import verify

BUILD = Path(__file__).resolve().parents[1] / "build"
MATERIALS = {
    "Orb": "Moon",
    "Thread": "Pulse",
    "Bat": "Membrane",
    "WingShard": "RoseJade",
}


def triangles(data, name):
    # The four legacy meshes are single-surface, unindexed triangle soups.
    assert b"BSTriShape" in data
    offset = data.index(bytes.fromhex("0704650000b00100")) + 8
    faces, count, size = struct.unpack_from("<HHI", data, offset)
    assert faces * 3 == count and size == count * 30
    for i in range(faces):
        tri = [
            struct.unpack_from("<3f", data, offset + 8 + (i * 3 + j) * 28)
            for j in range(3)
        ]
        if name == "Orb":
            uv = [(0.5 + x / 128, 0.5 + y / 128) for x, y, z in tri]
        elif name == "Bat":
            uv = [(0.5 + x / 39, 0.5 + y / 20) for x, y, z in tri]
        else:
            radius = 0.029 if name == "Thread" else 1.65
            length = 1 if name == "Thread" else 8
            # Cylindrical projection, unwrapped across the seam and centred at the tips.
            angles = [
                math.atan2(y, x) / math.tau
                for x, y, z in tri
                if math.hypot(x, y) > radius * 0.01
            ]
            if max(angles) - min(angles) > 0.5:
                angles = [a % 1 for a in angles]
            mid = sum(angles) / len(angles)
            uv = [
                (
                    angles.pop(0) if math.hypot(x, y) > radius * 0.01 else mid,
                    0.5 + z / length,
                )
                for x, y, z in tri
            ]
        (u, v), (s, t), (w, h) = uv
        if abs((s - u) * (h - v) - (w - u) * (t - v)) < 1e-7:
            uv = [(0.1, 0.2), (0.5, 0.85), (0.85, 0.2)]
        yield list(zip(tri, uv))


def build():
    dest = BUILD / "BingShuang-2.0.4.zip"
    with ZipFile(BUILD / "BingShuang-2.0.3.zip") as src, ZipFile(
        dest, "w", ZIP_DEFLATED, compresslevel=4
    ) as out:
        paths = {p.lower(): p for p in src.namelist()}
        changed = set()
        for path in src.namelist():
            data = src.read(path)
            name = Path(path).stem
            if (
                "/magic/" in path.lower()
                and name in MATERIALS
                and path.endswith(".nif")
            ):
                changed.add(name)
                material = MATERIALS[name]
                data = model(
                    "BingShuang",
                    name,
                    material,
                    list(triangles(data, name)),
                    (1, 0.14, 0.18),
                    0.95 if name != "Bat" else 0.32,
                )
                if name == "WingShard":
                    # The existing R5 file uses the _d suffix. Keep a compatible private alias.
                    out.writestr(
                        "textures/bingshuang/Magic/RoseJade.dds",
                        src.read(paths["textures/bingshuang/magic/rosejade_d.dds"]),
                    )
            out.writestr(path, data)
        assert changed == set(MATERIALS)
        for path, data in textures("bingshuang", ["Moon", "Membrane", "Pulse"]):
            out.writestr(path, data)
    verify(dest, 23)


if __name__ == "__main__":
    build()
