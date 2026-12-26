"""Offline release checks and contact sheet for both independent MO2 archives."""

import io
import struct
from pathlib import Path
from zipfile import ZipFile
from PIL import Image
from verify import verify

MODS = Path(__file__).resolve().parents[2] / "mods"
ICE = MODS / "bing-shuang/build"
SERANA = MODS / "serana-enhancement/build"
SERANA_ZIP = SERANA / "SeranaNocturne-0.4.3.zip"
ICE_ZIP = ICE / "BingShuang-2.0.4.zip"


def inspect_mesh(data):
    # SSE 100 single surface NIF with three texture slots and optional alpha.
    assert data.startswith(b"Gamebryo File Format, Version 20.2.0.7\n")
    assert data.count(b".dds") == 3
    offset = data.index(bytes.fromhex("0704650000b00100")) + 8
    faces, count, size = struct.unpack_from("<HHI", data, offset)
    assert count == faces * 3 and size == count * 30
    for i in range(faces):
        (u, v), (s, t), (w, h) = [
            struct.unpack_from("<2e", data, offset + 24 + (3 * i + j) * 28)
            for j in range(3)
        ]
        assert abs((s - u) * (h - v) - (w - u) * (t - v)) > 1e-10, (i, u, v, s, t, w, h)


def verify_package_assets():
    verify(SERANA_ZIP, 11)
    verify(ICE_ZIP, 23)
    with ZipFile(ICE / "BingShuang-2.0.3.zip") as old, ZipFile(ICE_ZIP) as ice, ZipFile(
        SERANA_ZIP
    ) as serana:
        assert not set(p.lower() for p in ice.namelist()) & set(
            p.lower() for p in serana.namelist()
        )
        assert ice.testzip() is None and serana.testzip() is None
        changed = [
            p for p in old.namelist() if old.getinfo(p).CRC != ice.getinfo(p).CRC
        ]
        assert len(changed) == 4 and {Path(p).name for p in changed} == {
            "Bat.nif",
            "Orb.nif",
            "Thread.nif",
            "WingShard.nif",
        }
        for p in changed:
            inspect_mesh(ice.read(p))
        for p in serana.namelist():
            if "/magic/" in p.lower() and p.endswith(".nif"):
                inspect_mesh(serana.read(p))
        assert serana.read("SKSE/Plugins/SeranaNocturne.dll").startswith(b"MZ")
        sheet = Image.new("RGB", (1200, 600), (13, 9, 22))
        for i, n in enumerate(
            ["Seal", "Hex", "Void", "Wisp", "Moon", "Membrane", "Pulse", "RoseJade"]
        ):
            z = serana if i < 4 else ice
            data = z.read(next(k for k in z.namelist() if k.endswith("/" + n + ".dds")))
            im = Image.open(io.BytesIO(data)).convert("RGBA")
            assert im.width >= 512 and im.width == im.height
            assert im.getextrema()[0][1] - im.getextrema()[0][0] > 25
            im = im.resize((280, 280))
            sheet.paste(im, (i % 4 * 300 + 10, i // 4 * 300 + 10), im)
        sheet.save(SERANA / "materials.png")


if __name__ == "__main__":
    verify_package_assets()
    print("Archive integrity, isolation, UV and texture checks passed")
