"""Private, disposable RaceMenu fitting profile. Read the installed face, never edit it."""

import json
import struct as st
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

from appearance import MO, PROFILE, GAME, FACE, TINT, PRIVATE, LOCAL
from build import sub, p, u, z, record, fields, group, records

VERSION = "1.0.0"
NAME = "Serana-HairLab"
ESP = NAME + ".esp"
CG = "SKSE/Plugins/CharGen/"
PARTS = {0: 0x5150F, 1: LOCAL + 0x817, 2: 0x51548, 6: LOCAL + 0x818}
NAMES = [
    "FemaleMouthHumanoidDefault",
    "0_FemaleHeadFest_1",
    "FemaleEyesHumanHazelBrown",
    "",
    "",
    "",
    "0_FemaleBrowsFest_1",
]
COUNT = {0: 141, 1: 3832, 2: 176, 6: 371}


class Mesh:
    """Parse SSE block boundaries. Only the matched dynamic shape and its data change."""

    def __init__(self, raw):
        i = raw.index(b"\n") + 1
        ver, endian, user, count, stream = st.unpack_from("<IBIII", raw, i)
        assert (ver, endian, user, stream) == (0x14020007, 1, 12, 100)
        i += 17
        for _ in range(3):
            i += 1 + raw[i]

        def read():
            nonlocal i
            size = u(raw, i)
            i += 4 + size
            return raw[i - size : i]

        n = st.unpack_from("<H", raw, i)[0]
        i += 2
        types = [read() for _ in range(n)]
        self.types = [types[j] for j in st.unpack_from(f"<{count}H", raw, i)]
        i += count * 2
        self.prefix = raw[:i]
        sizes = st.unpack_from(f"<{count}I", raw, i)
        i += 4 * count
        n = u(raw, i)
        i += 8
        self.names = [read() for _ in range(n)]
        assert u(raw, i) == 0
        i += 4
        self.blocks = []
        for size in sizes:
            self.blocks.append(raw[i : i + size])
            i += size
        self.footer = raw[i:]
        assert len(self.footer) >= 8

    def encode(self):
        return (
            self.prefix
            + b"".join(p(len(b)) for b in self.blocks)
            + p(len(self.names))
            + p(max(map(len, self.names)))
            + b"".join(p(len(x)) + x for x in self.names)
            + p(0)
            + b"".join(self.blocks)
            + self.footer
        )

    def shape(self, name=None):
        (index,) = [
            i
            for i, t in enumerate(self.types)
            if t == b"BSDynamicTriShape"
            and (name is None or self.names[u(self.blocks[i])] == name)
        ]
        return index

    def bones(self, shape):
        skin = self.blocks[u(self.blocks[shape], 88)]
        return [
            self.names[u(self.blocks[u(skin, 16 + 4 * i)])] for i in range(u(skin, 12))
        ]


def bake(face, donor, kind):
    source = face.shape(NAMES[kind].encode())
    dest = donor.shape()
    a, b = face.blocks[source], donor.blocks[dest]
    assert a[100:124] == b[100:124] and len(a) == len(b) == 124 + COUNT[kind] * 16
    assert face.bones(source) == donor.bones(dest)
    # Keep the standalone node hierarchy, references and shader class. The skin
    # partition and bind data must follow the dynamic vertices as a unit.
    donor.blocks[dest] = b[:72] + a[72:88] + b[88:124] + a[124:]
    src_skin = face.blocks[u(a, 88)]
    dst_skin = donor.blocks[u(b, 88)]
    assert (
        src_skin[12:16] == dst_skin[12:16]
        and src_skin[16 + 4 * u(src_skin, 12) :] == dst_skin[16 + 4 * u(dst_skin, 12) :]
    )
    for off, t in [(0, b"NiSkinData"), (4, b"NiSkinPartition")]:
        i, j = u(src_skin, off), u(dst_skin, off)
        assert face.types[i] == donor.types[j] == t
        donor.blocks[j] = face.blocks[i]
    if kind != 1:
        assert face.types[source + 5] == b"BSShaderTextureSet"
        donor.blocks[donor.types.index(b"BSShaderTextureSet")] = face.blocks[source + 5]
    data = donor.encode()
    check = Mesh(data)
    assert check.blocks[check.shape()][124:] == a[124:]
    assert check.bones(check.shape()) == face.bones(source)
    return data


def build():
    assert PROFILE.name == "dev"
    dirs = [MO / "overwrite"] + [
        MO / "mods" / x[1:]
        for x in (PROFILE / "modlist.txt").read_text("utf-8-sig").splitlines()
        if x.startswith("+")
    ]
    (mod,) = [d for d in dirs if d.name.endswith("-SeranaNocturne")]

    def asset(path):
        return next((d / path).read_bytes() for d in dirs if (d / path).is_file())

    raw = asset("meshes/" + FACE)
    assert raw == (mod / "meshes" / FACE).read_bytes()
    face = Mesh(raw)
    assert face.encode() == raw
    data = GAME / "SkyrimSE/Data"
    parts = {
        j: list(fields(b))
        for file in (data / "Skyrim.esm", mod / "SeranaNocturne.esp")
        for t, j, _, b in records(file.read_bytes())
        if t == "HDPT" and j in PARTS.values()
    }
    paths = {}
    hdpts = []
    for kind, j in PARTS.items():
        part = parts[j]
        src = dict(part)
        assert u(src["PNAM"]) == kind and src["EDID"] == z(NAMES[kind])
        donor = Mesh(asset("meshes/" + src["MODL"][:-1].decode()))
        model = f"SeranaHairLab\\Part{kind}.nif"
        paths["meshes/" + model.replace("\\", "/")] = bake(face, donor, kind)
        editor = f"SNLabPart{kind}"
        face.names[face.names.index(src["EDID"][:-1])] = editor.encode()
        # Selectable female parts. Preserve expression and sculpt hosts but
        # skip racial deltas, already present in the exported geometry.
        body = sub("EDID", z(editor)) + sub("FULL", z(editor)) + sub("MODL", z(model))
        body += sub("DATA", b"\x05") + sub("PNAM", p(kind))
        for k, v in part:
            if k == "NAM0":
                morph = u(v)
            if k == "NAM1" and morph in (1, 2):
                body += sub("NAM0", p(morph)) + sub("NAM1", v)
        body += sub("RNAM", p(0xA8033))
        hdpts.append(record("HDPT", 0x1000800 + kind, 0, body))
        print(editor, COUNT[kind], "vertices verified")
    paths[CG + NAME + ".nif"] = face.encode()
    paths[CG + NAME + ".dds"] = asset("textures/" + TINT)
    assert paths[CG + NAME + ".dds"].startswith(b"DDS ")
    tex = {
        0: PRIVATE + "body\\femalehead.dds",
        1: PRIVATE + "body\\femalehead_msn.dds",
        2: PRIVATE + "body\\femalehead_sk.dds",
        3: "Actors\\Character\\Male\\BlankDetailmap.dds",
        7: PRIVATE + "body\\femalehead_s.dds",
    }
    tx = sub("EDID", z("SNLabSkin")) + sub("OBND", bytes(12))
    for k, v in tex.items():
        if k != 3:
            assert asset("textures/" + v).startswith(b"DDS ")
        tx += sub("TX%02d" % {2: 3, 3: 4}.get(k, k), z(v))
    tx += sub("DNAM", b"\x06\x00")
    head = sub("HEDR", st.pack("<fII", 1.7, 7, 0x809)) + sub("CNAM", z(NAME))
    head += sub("MAST", z("Skyrim.esm")) + sub("DATA", bytes(8))
    paths[ESP] = (
        record("TES4", 0, 0, head)
        + group(b"TXST", 0, record("TXST", 0x1000808, 0, tx))
        + group(b"HDPT", 0, b"".join(hdpts))
    )
    plugins = {
        p.name.lower(): p
        for d in reversed(dirs)
        if d.is_dir()
        for p in d.iterdir()
        if p.suffix.lower() in (".esm", ".esp", ".esl")
    }
    active = [
        x[1:].lower()
        for x in (PROFILE / "plugins.txt").read_text("utf-8-sig").splitlines()
        if x.startswith("*")
    ]

    def full(name):
        with plugins[name].open("rb") as f:
            return not name.endswith(".esl") and not u(f.read(12), 8) & 512

    index = 5 + sum(map(full, active))
    assert index < 254 and ESP.lower() not in active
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
        "actor": {"hairColor": 0xFFEDC6, "headTexture": ESP + "|000808", "weight": 100},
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
                "color": 0xFFEDEBF6,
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
    archive = Path(__file__).resolve().parents[1] / "build" / f"{NAME}-{VERSION}.zip"
    with ZipFile(archive, "w", ZIP_DEFLATED) as out:
        for k, v in paths.items():
            out.writestr(k, v)
    with ZipFile(archive) as check:
        assert check.testzip() is None
        assert all(check.read(k) == v for k, v in paths.items())
        assert [t for t, *_ in records(check.read(ESP)) if t != "TES4"] == ["TXST"] + [
            "HDPT"
        ] * 4
    print(archive, hex(index))
    return paths


if __name__ == "__main__":
    build()
