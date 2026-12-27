"""Build a RaceMenu test face from the active BingShuang installation, without its hair."""

import json
from pathlib import Path
import struct as st
import sys
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
# Share the offline NIF reader only. No Serana plugin is a runtime requirement.
sys.path.insert(0, str(ROOT.parent / "serana-enhancement/source"))
from hairlab import (
    Mesh,
    CG,
    MO,
    PROFILE,
    GAME,
    fields,
    records,
    p,
    u,
    z,
    group,
    record,
    sub,
)

NAME = "BingShuang-HairLab"
VERSION = "1.0.0"
ESP = NAME + ".esp"
PARTS = {
    0: ("FemaleMouthHumanoidDefault", 141),
    1: ("BingShuangHead", 996),
    2: ("FemaleEyesHumanHazelBrown", 176),
    6: ("FemaleBrowsHuman01", 102),
}
SKIN = "bingshuang\\actors\\character\\bingshuang\\"
ORIGIN = "BingShuang.esp"


def extract(face, kinds, sculpt=False):
    """Keep whole shape subtrees. Remap all references including the bone lists."""
    blocks = face.blocks
    shapes = [face.shape(PARTS[k][0].encode()) for k in kinds]
    root = 5
    assert (
        face.types[root] == b"NiNode"
        and face.names[u(blocks[root])] == b"BSFaceGenNiNodeSkinned"
    )
    bones = set()
    children = []
    for i, k in zip(shapes, kinds):
        assert len(blocks[i]) == 124 + PARTS[k][1] * 16
        assert u(blocks[i], 88) == i + 1 and u(blocks[i], 92) == i + 4
        assert (
            u(blocks[i + 4], 40) == i + 5 and face.types[i + 5] == b"BSShaderTextureSet"
        )
        skin = blocks[i + 1]
        assert [u(skin, o) for o in (0, 4, 8)] == [i + 2, i + 3, root]
        bones.update(u(skin, 16 + 4 * j) for j in range(u(skin, 12)))
        alpha = u(blocks[i], 96)
        assert alpha in (0xFFFFFFFF, i + 6)
        children.extend(range(i, i + 6 + (alpha == i + 6)))
    ids = (
        [0] + sorted(bones) + [root] + children
        if sculpt
        else [root] + sorted(bones) + children
    )
    mapping = {old: new for new, old in enumerate(ids)}
    assert len(ids) == len(mapping)

    def refs(items):
        return p(len(items)) + b"".join(p(mapping[x]) for x in items) + p(0)

    result = Mesh(face.encode())
    result.blocks = [blocks[x] for x in ids]
    result.types = [face.types[x] for x in ids]

    def change(old, offset, new):
        j = mapping[old]
        b = result.blocks[j]
        result.blocks[j] = b[:offset] + p(new) + b[offset + 4 :]

    if sculpt:
        result.blocks[0] = blocks[0][:72] + refs(sorted(bones) + [root])
    else:
        result.names[u(blocks[root])] = b"Scene Root"
    result.blocks[mapping[root]] = blocks[root][:72] + refs(
        shapes if sculpt else sorted(bones) + shapes
    )
    for i, k in zip(shapes, kinds):
        result.names[u(blocks[i])] = f"BSLabPart{k}".encode()
        for offset in (88, 92, 96):
            v = u(blocks[i], offset)
            if v != 0xFFFFFFFF:
                change(i, offset, mapping[v])
        skin = blocks[i + 1]
        for offset in (0, 4, 8, *range(16, 16 + 4 * u(skin, 12), 4)):
            change(i + 1, offset, mapping[u(skin, offset)])
        change(i + 4, 40, mapping[i + 5])
        if k == 1 and not sculpt:
            # Player skin tint comes from RaceMenu, never overlay the NPC tint twice.
            v = blocks[i + 5]
            pos = 4
            for _ in range(6):
                pos += 4 + u(v, pos)
            end = pos + 4 + u(v, pos)
            assert b"facetint" in v[pos:end].lower()
            result.blocks[mapping[i + 5]] = v[:pos] + p(0) + v[end:]
    # Write a fresh type table so the preview includes no orphan hair geometry.
    header = face.prefix
    start = header.index(b"\n") + 1
    off = start + 17
    for _ in range(3):
        off += 1 + header[off]
    types = list(dict.fromkeys(result.types))
    result.prefix = (
        header[: start + 9]
        + p(len(ids))
        + header[start + 13 : off]
        + st.pack("<H", len(types))
        + b"".join(p(len(t)) + t for t in types)
        + b"".join(st.pack("<H", types.index(t)) for t in result.types)
    )
    raw = result.encode()
    test = Mesh(raw)
    assert test.encode() == raw and test.types.count(b"BSDynamicTriShape") == len(kinds)
    for k, old in zip(kinds, shapes):
        new = test.shape(f"BSLabPart{k}".encode())
        assert test.blocks[new][124:] == blocks[old][124:] and test.bones(
            new
        ) == face.bones(old)
        assert test.blocks[new + 3] == blocks[old + 3]
    return raw


def build():
    dirs = [MO / "overwrite"] + [
        MO / "mods" / line[1:]
        for line in (PROFILE / "modlist.txt").read_text("utf-8-sig").splitlines()
        if line.startswith("+")
    ]
    active = [
        s[1:].lower()
        for s in (PROFILE / "plugins.txt").read_text("utf-8-sig").splitlines()
        if s.startswith("*")
    ]
    assert ORIGIN.lower() in active
    mod = next(d for d in dirs if (d / ORIGIN).is_file())

    def read(path):
        file = next(d / path for d in dirs if (d / path).is_file())
        assert file.is_relative_to(mod)
        return file.read_bytes()

    face = Mesh(
        read(f"meshes/actors/character/facegendata/facegeom/{ORIGIN}/00000805.nif")
    )
    tint = read(f"textures/actors/character/facegendata/facetint/{ORIGIN}/00000805.dds")
    paths = {
        CG + NAME + ".dds": tint,
        CG + NAME + ".nif": extract(face, list(PARTS), True),
    }
    parts = {}
    for src in (GAME / "SkyrimSE/Data/Skyrim.esm", mod / ORIGIN):
        for t, j, _, blob in records(src.read_bytes()):
            if t == "HDPT":
                row = list(fields(blob))
                parts[dict(row)["EDID"]] = row
    body = b""
    for k, (name, count) in PARTS.items():
        row = parts[z(name)]
        assert u(dict(row)["PNAM"]) == k
        path = f"BingShuangHairLab\\Part{k}.nif"
        mesh = extract(face, [k])
        paths["meshes/" + path.replace("\\", "/")] = mesh
        textures = Mesh(mesh)
        v = textures.blocks[textures.types.index(b"BSShaderTextureSet")]
        pos = 4
        for _ in range(u(v)):
            size = u(v, pos)
            if size:
                assert read(v[pos + 4 : pos + 4 + size].decode()).startswith(b"DDS ")
            pos += 4 + size
        ed = z(f"BSLabPart{k}")
        part = (
            sub("EDID", ed)
            + sub("FULL", ed)
            + sub("MODL", z(path))
            + sub("DATA", b"\x05")
            + sub("PNAM", p(k))
        )
        for field, val in row:
            if field == "NAM0":
                morph = u(val)
            if field == "NAM1" and morph in (1, 2):
                part += sub("NAM0", p(morph)) + sub("NAM1", val)
        body += record("HDPT", 0x1000800 + k, 0, part + sub("RNAM", p(0xA8033)))
        print(name, count, "vertices and bindings verified")
    tex = {
        0: SKIN + "femalehead.dds",
        1: SKIN + "femalehead_msn.dds",
        2: SKIN + "femalehead_sk.dds",
        3: "Actors\\Character\\Male\\BlankDetailmap.dds",
        7: SKIN + "femalehead_s.dds",
    }
    tx = sub("EDID", z("BSLabSkin")) + sub("OBND", bytes(12))
    for k, v in tex.items():
        tx += sub("TX%02d" % {2: 3, 3: 4}.get(k, k), z(v))
    tx += sub("DNAM", b"\x06\x00")
    header = (
        sub("HEDR", st.pack("<fII", 1.7, 7, 0x809))
        + sub("CNAM", z(NAME))
        + sub("MAST", z("Skyrim.esm"))
        + sub("DATA", bytes(8))
    )
    paths[ESP] = (
        record("TES4", 0, 0, header)
        + group(b"TXST", 0, record("TXST", 0x1000808, 0, tx))
        + group(b"HDPT", 0, body)
    )
    plugins = {
        p.name.lower(): p
        for d in reversed(dirs)
        if d.is_dir()
        for p in d.iterdir()
        if p.suffix.lower() in (".esm", ".esp", ".esl")
    }

    def is_full(n):
        with plugins[n].open("rb") as f:
            return not n.endswith(".esl") and not u(f.read(12), 8) & 512

    if ESP.lower() in active:
        active = active[: active.index(ESP.lower())]
    index = 5 + sum(map(is_full, active))
    assert index < 254
    choices = [
        (ESP, 0x800),
        (ESP, 0x801),
        ("Skyrim.esm", 0xEC1B2),
        ("Skyrim.esm", 0x511A7),
        (ESP, 0x802),
        (ESP, 0x806),
    ]
    preset = {
        "version": {
            "formatVersion": 3,
            "runtimeVersion": 17039392,
            "signature": 1163086675,
            "skseVersion": 33554736,
        },
        "actor": {"hairColor": 0xFFFFFF, "headTexture": ESP + "|000808", "weight": 100},
        "mods": [{"index": 0, "name": "Skyrim.esm"}, {"index": index, "name": ESP}],
        "modNames": ["Skyrim.esm", ESP],
        "headParts": [
            {
                "formId": fid + ((index << 24) if name == ESP else 0),
                "formIdentifier": f"{name}|{fid:06X}",
                "type": i,
            }
            for i, (name, fid) in enumerate(choices)
        ],
        "faceTextures": [{"index": k, "texture": v} for k, v in tex.items()],
        "tintInfo": [
            {
                "index": 0,
                "color": 0xFFF7FBFF,
                "texture": "Actors\\Character\\Character Assets\\TintMasks\\SkinTone.dds",
            }
        ],
        "morphs": {
            "custom": [],
            "default": {
                "morphs": [0] * 18 + [3.4028234663852886e38],
                "presets": [4294967295] * 4,
            },
            "sculpt": None,
            "sculptDivisor": 10000,
        },
    }
    paths[CG + "Presets/" + NAME + ".jslot"] = json.dumps(preset, indent=2).encode()
    archive = ROOT / "build" / f"{NAME}-{VERSION}.zip"
    archive.parent.mkdir(exist_ok=True)
    with ZipFile(archive, "w", ZIP_DEFLATED) as out:
        for k, v in paths.items():
            out.writestr(k, v)
    with ZipFile(archive) as out:
        assert out.testzip() is None and all(out.read(k) == v for k, v in paths.items())
        assert [t for t, *_ in records(out.read(ESP)) if t != "TES4"] == ["TXST"] + [
            "HDPT"
        ] * 4
    print(archive, hex(index))


if __name__ == "__main__":
    build()
