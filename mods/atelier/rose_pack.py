"""Standalone ESL-flagged fitting plugin. No NPC overrides or distribution."""

import struct
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "heirlooms"))
from build import p, record, records, z

ROOT = HERE / "build/Rose"
PLUGIN = "AtelierRose.esp"
TITLE = "荆棘女王 · 绯棘礼裙"
MODEL = r"Atelier\Rose\ThornQueen.nif"
DISPLAY = r"Atelier\Rose\ThornQueenGO.nif"
LOCAL = 0x02000000
ITEM = LOCAL + 0x800
ADDON = LOCAL + 0x801
KEYWORD = LOCAL + 0x802
BODY = p(4) + p(2)
RACES = [
    0x13741,
    0x13742,
    0x13743,
    0x13744,
    0x13746,
    0x13747,
    0x13748,
    0x13749,
    0x8883C,
    0x8883D,
    0x88840,
    0x88844,
    0x88794,
    0xA82B9,
    0x88846,
    0x88884,
    0x0100E88A,
]


def group(sig, fid, fields):
    data = record(sig, fid, fields)
    return b"GRUP" + p(len(data) + 24) + sig + bytes(12) + data


def plugin():
    header = [
        (b"HEDR", struct.pack("<fII", 1.7, 8, 0x804)),
        (b"CNAM", z("Atelier Rose 0.1.0")),
    ]
    for master in ["Skyrim.esm", "Dawnguard.esm"]:
        header.extend([(b"MAST", z(master)), (b"DATA", bytes(8))])
    blob = record(b"TES4", 0, header, 0x200)
    blob += group(b"KYWD", KEYWORD, [(b"EDID", z("AtelierHeirloom"))])
    blob += group(
        b"ARMO",
        ITEM,
        [
            (b"EDID", z("AtelierRoseQueen")),
            (b"OBND", struct.pack("<6h", -14, -13, -23, 14, 13, 23)),
            (b"FULL", z(TITLE)),
            (b"MOD2", z(DISPLAY)),
            (b"MOD4", z(DISPLAY)),
            (b"BOD2", BODY),
            (b"RNAM", p(0x19)),
            (b"KSIZ", p(4)),
            (b"KWDA", p(0x6BBE8) + p(0x8F95B) + p(0xA8657) + p(KEYWORD)),
            (b"DESC", z("绮装阁 · 绯棘试装版")),
            (b"MODL", p(ADDON)),
            (b"DATA", struct.pack("<If", 1200, 2.5)),
            (b"DNAM", p(0)),
        ],
    )
    blob += group(
        b"COBJ",
        LOCAL + 0x803,
        [
            (b"EDID", z("AtelierRoseQueenForge")),
            (b"COCT", p(1)),
            (b"CNTO", p(0xDB5D2) + p(1)),
            (b"CNAM", p(ITEM)),
            (b"BNAM", p(0x88105)),
            (b"NAM1", b"\x01\0"),
        ],
    )
    blob += group(
        b"ARMA",
        ADDON,
        [
            (b"EDID", z("AtelierRoseQueenAA")),
            (b"BOD2", BODY),
            (b"RNAM", p(0x19)),
            (b"DNAM", struct.pack("<8Bf", 5, 8, 0, 0, 0, 0, 0, 23, 0.5)),
            (b"MOD3", z(MODEL)),
        ]
        + [(b"MODL", p(r)) for r in RACES],
    )
    rows = {i: (sig, dict(fields)) for sig, i, _, fields in records(blob)}
    assert len(rows) == 5 and rows[ITEM][1][b"MODL"] == p(ADDON)
    assert rows[ITEM][1][b"FULL"] == z(TITLE)
    assert rows[LOCAL + 0x803][1][b"CNAM"] == p(ITEM)
    assert rows[ADDON][1][b"MOD3"] == z(MODEL)
    for path in [MODEL, DISPLAY]:
        data = (ROOT / "meshes" / path).read_bytes()
        assert data.startswith(b"Gamebryo") and (
            b"BSDismemberSkinInstance" in data
        ) == (path == MODEL)
        for texture in (ROOT / "textures").rglob("*.dds"):
            assert (
                str(texture.relative_to(ROOT)).encode() in data
                and texture.read_bytes()[:4] == b"DDS "
            )
    assert len(list(ROOT.rglob("*.dds"))) == 16
    (ROOT / PLUGIN).write_bytes(blob)
    out = ROOT.parent / "AtelierRose-0.1.0.zip"
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=3) as arc:
        for path in sorted(ROOT.rglob("*")):
            if path.is_file():
                arc.write(path, path.relative_to(ROOT))
    with zipfile.ZipFile(out) as arc:
        assert len(arc.namelist()) == 19 and arc.testzip() is None
    print(out, TITLE, hex(ITEM))


if __name__ == "__main__":
    plugin()
