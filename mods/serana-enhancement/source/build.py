"""Build combat, chapter one, the actor appearance and two private outfits."""

import struct as st
import sys
import dialogue
import zlib
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parents[1] / "tools/magic_fx"))
from art import assets
from verify import verify

NAME = "SeranaNocturne"
VERSION = "1.1.7"
LOCAL = 0x03000000
ORDER = [
    "GLOB",
    "TXST",
    "HDPT",
    "MGEF",
    "SPEL",
    "ARMO",
    "BOOK",
    "NPC_",
    "DIAL",
    "QUST",
    "ARMA",
    "DLBR",
    "OTFT",
]
MASTERS = ["Skyrim.esm", "Update.esm", "Dawnguard.esm"]


def u(b, i=0):
    return st.unpack_from("<I", b, i)[0]


def p(i):
    return st.pack("<I", i)


def z(s):
    return s.encode() + b"\0"


def sub(k, v):
    return k.encode() + st.pack("<H", len(v)) + v


def fields(a):
    i = 0
    while i < len(a):
        k, n = st.unpack_from("<4sH", a, i)
        i += 6
        yield k.decode(), a[i : i + n]
        i += n
    assert i == len(a)


def records(b, i=0, end=None):
    end = len(b) if end is None else end
    while i < end:
        t, n, flags, j = st.unpack_from("<4sIII", b, i)
        if t == b"GRUP":
            assert n >= 24
            yield from records(b, i + 24, i + n)
            i += n
            continue
        a = b[i + 24 : i + 24 + n]
        if flags & 0x40000:
            size = u(a)
            a = zlib.decompress(a[4:])
            assert len(a) == size
        yield t.decode(), j, flags & ~0x40000, a
        i += 24 + n
    assert i == end


def record(t, j, flags, a):
    return st.pack("<4sIIIII", t.encode(), len(a), flags, j, 0, 44) + a


def group(label, kind, data):
    return b"GRUP" + p(len(data) + 24) + label + p(kind) + bytes(8) + data


def plugin(groups, masters):
    body = b"".join(
        group(t.encode(), 0, b"".join(groups[t])) for t in ORDER if groups[t]
    )
    count = (
        len(groups["DIAL"])
        + sum(1 for _ in records(body))
        + sum(bool(groups[t]) for t in ORDER)
    )
    h = sub("HEDR", st.pack("<fII", 1.7, count, 0xFFF)) + sub("CNAM", z(NAME))
    for m in masters:
        h += sub("MAST", z(m)) + sub("DATA", bytes(8))
    return record("TES4", 0, 0x200, h) + body


# Native enum order. The first fourteen are visible skill records, the rest are
# private instant or short-lived payloads. Never add offensive spells to NPC AI.
SKILLS = [
    ("Volley", "暗影魔矢", 60),
    ("Grip", "暗影之握", 1),
    ("Rend", "灵魂撕裂", 1),
    ("Blight", "死亡凋零", 12),
    ("Order", "亡者敕令", 30),
    ("Escape", "暗影遁形", 2),
    ("Night", "永夜降临", 15),
    ("Drain", "鲜血虹吸", 3),
    ("Curse", "血之诅咒", 1),
    ("Verdict", "鲜血裁决", 1),
    ("Cage", "血之牢笼", 1),
    ("Feast", "鲜血盛宴", 5),
    ("Ward", "血之庇护", 6),
    ("Ancestor", "血族真祖", 20),
    ("Mist", "暗影虚化", 2),
    ("Rescue", "血雾庇护", 3),
    ("Shade", "永夜侍从", 15),
    ("Damage", "夜蚀", 0),
    ("Absorb", "汲取", 0),
    ("Mana", "噬魔", 0),
    ("Bind", "暗影束缚", 3),
    ("Weak", "凋零", 1),
    ("Suppress", "枯竭", 1),
]
# actor value, archetype, flags, associated form
SPECIAL = {
    "Order": (-1, 18, 0x8401C08, 0x020045B4),
    "Shade": (-1, 18, 0x8401C08, 0x020045B7),
    "Mist": (-1, 41, 0xC00, 0),
    "Rescue": (-1, 41, 0xC00, 0),
    "Damage": (24, 0, 0x8A05, 0),
    "Absorb": (24, 4, 0x8A05, 0),
    "Mana": (25, 0, 0x8A05, 0),
    "Bind": (30, 0, 0x8807, 0),
    "Weak": (154, 0, 0x8807, 0),
    "Suppress": (155, 0, 0x8807, 0),
}


def spells(beauty=None):
    from appearance import Appearance

    beauty = beauty or Appearance()
    groups = {k: [] for k in ORDER}
    for i, (key, title, duration) in enumerate(SKILLS):
        av, arch, flags, assoc = SPECIAL.get(key, (-1, 1, 0xC00, 0))
        delivery = 0 if i < 17 else 3
        data = bytearray(152)
        st.pack_into("<IfIii", data, 0, flags, 0, assoc, -1, -1)
        st.pack_into("<Ii", data, 64, arch, av)
        st.pack_into("<IIi", data, 80, 1, delivery, -1)
        effect = LOCAL + 0x900 + i
        body = (
            sub("EDID", z(NAME + "Effect" + key))
            + sub("FULL", z(title))
            + sub("DATA", data)
            + sub("DNAM", z(""))
        )
        groups["MGEF"].append(record("MGEF", effect, 0, body))
        spit = st.pack("<IIIfIIIfI", 0, 1, 0, 0, 1, delivery, 0, 0, 0)
        body = (
            sub("EDID", z(NAME + key))
            + sub("OBND", bytes(12))
            + sub("FULL", z(title))
            + sub("ETYP", p(0x13F45))
            + sub("DESC", z(""))
            + sub("SPIT", spit)
            + sub("EFID", p(effect))
            + sub("EFIT", st.pack("<fII", 1 if delivery else 0, 0, duration))
        )
        groups["SPEL"].append(record("SPEL", LOCAL + 0x950 + i, 0, body))
    beauty.add(groups)
    dialogue.add(groups)
    return plugin(groups, MASTERS)


def check(data):
    rows = list(records(data))
    assert rows[0][:3] == ("TES4", 0, 0x200)
    assert [v for k, v in fields(rows[0][3]) if k == "MAST"] == list(map(z, MASTERS))
    assert sum(t in ("MGEF", "SPEL") for t, *_ in rows) == 2 * len(SKILLS)
    assert sum(t == "INFO" for t, *_ in rows) == 1 + len(dialogue.EXTRA) + len(
        dialogue.graph()[0]
    )
    ids = {fid: (kind, dict(fields(body))) for kind, fid, _, body in rows}
    assert len(ids) == len(rows)
    for i, (key, title, duration) in enumerate(SKILLS):
        kind, spell = ids[LOCAL + 0x950 + i]
        assert (
            kind == "SPEL"
            and spell["FULL"] == z(title)
            and spell["EDID"] == z(NAME + key)
        )
        effect = LOCAL + 0x900 + i
        assert spell["EFID"] == p(effect) and ids[effect][0] == "MGEF"
        data = ids[effect][1]["DATA"]
        assert len(data) == 152 and u(data, 84) == u(spell["SPIT"], 20) == (
            0 if i < 17 else 3
        )
        assert u(spell["EFIT"], 4) == 0 and u(spell["EFIT"], 8) == duration
    print("Verified 7 shadow + 7 blood skills and 9 internal spells")


if __name__ == "__main__":
    dest = ROOT / "build" / f"{NAME}-{VERSION}.zip"
    dest.parent.mkdir(exist_ok=True)
    dll = ROOT / "native/build/windows/x64/release" / (NAME + ".dll")
    staging = dest.with_suffix(".partial")
    import appearance

    beauty = appearance.Appearance()
    with ZipFile(staging, "w", ZIP_DEFLATED, compresslevel=2) as out:
        out.write(dll, "SKSE/Plugins/" + dll.name)
        main = spells(beauty)
        out.writestr(NAME + ".esp", main)
        out.writestr(appearance.FORWARD, appearance.forward(main))
        beauty.write(out)
        dialogue.assets(out, dest.parent)
        for path, blob in assets():
            out.writestr(path, blob)
    with ZipFile(staging) as src:
        check(src.read(NAME + ".esp"))
        from check_chapter import check as check_chapter

        check_chapter(src)
        appearance.check(src)
        assert src.testzip() is None
    verify(staging, 14)
    staging.replace(dest)
