"""Local, private Serana assets. Read source packages without changing their files."""

from pathlib import Path
import struct as st
import sys
from zipfile import ZipFile
from collections import defaultdict
import xml.etree.ElementTree as ET
from dialogue import GAME
import bellaw
from build import fields, records, record, sub, u, p, z, LOCAL

CACHE = (
    Path(__file__).resolve().parents[1] / "build/SeranaNocturne-appearance-inputs.zip"
)
MO = GAME / "MO2"
PROFILE = MO / "profiles/dev"
SOURCE = "Fester.esp"
FORWARD = "SeranaNocturne - Appearance.esp"
FACE = r"actors\character\facegendata\facegeom\dawnguard.esm\00002b6c.nif"
TINT = r"actors\character\facegendata\facetint\dawnguard.esm\00002b6c.dds"
PRIVATE = "serananocturne\\appearance\\"
ACTOR = 0x02002B6C
NORD = 0x13746
CURED = 0x0200E88A
HOOD = 0x0200E6A0
HAIR = LOCAL + 0x819
WIG = 0x04000803
DEFAULT, SECOND = LOCAL + 0x850, LOCAL + 0x851
QT = "QianTuCollection.esp"
LUX = "Luxury Collection.esp"
EARS = "[Witchy] Fashion Cloudy Bling.esp"
# Source, editor ID, slot, name. The first four pieces form the default outfit.
GEAR = [
    (QT, "hujia355", 32, "辉火鳞萤"),
    (QT, "hujia355pijian", 44, "辉火鳞萤 · 披肩"),
    (LUX, "Delirium01", 37, "迷狂 · 白色高跟鞋"),
    (EARS, "E11a", 43, "天使羽毛 · 耳环"),
    (QT, "hujia378", 32, "芳姿天华"),
    (QT, "hujia378shou", 33, "芳姿天华 · 手套"),
]
SKIN = {0x4000800 + i: LOCAL + 0x810 + i for i in range(9)}
del SKIN[WIG]
SKIN[0x4029014] = HAIR
SHOES = {0x100093E: LOCAL + 0x840, 0x100093F: LOCAL + 0x841}


def vanilla():
    with (GAME / "SkyrimSE/Data/Dawnguard.esm").open("rb") as f:
        f.seek(u(f.read(24), 4), 1)
        while a := f.read(24):
            assert a[:4] == b"GRUP" and u(a, 4) >= 24
            if a[8:12] == b"NPC_":
                for t, j, flags, b in records(f.read(u(a, 4) - 24)):
                    if j == ACTOR:
                        assert t == "NPC_" and flags == 0
                        return list(fields(b))
                break
            f.seek(u(a, 4) - 24, 1)
    raise ValueError("DLC1Serana missing")


def nif(blob, remap):
    # Rebuild length-prefixed path strings and block sizes. Preserve all geometry,
    # bones, shader parameters, extra data indices and the original footer.
    i = blob.index(b"\n") + 1
    ver, endian, user, count, stream = st.unpack_from("<IBIII", blob, i)
    assert (ver, endian, user) == (0x14020007, 1, 12) and stream in (83, 100)
    i += 17
    for _ in range(3):
        i += 1 + blob[i]
    nt = st.unpack_from("<H", blob, i)[0]
    i += 2

    def read():
        nonlocal i
        size = u(blob, i)
        i += 4 + size
        return blob[i - size : i]

    def sized(v):
        return p(len(v)) + v

    types = [read() for _ in range(nt)]
    indices = st.unpack_from(f"<{count}H", blob, i)
    i += 2 * count
    header = blob[:i]
    lengths = st.unpack_from(f"<{count}I", blob, i)
    i += 4 * count
    n = u(blob, i)
    i += 8
    strings = [remap(read()) for _ in range(n)]
    assert u(blob, i) == 0
    i += 4
    blocks = []
    for index, size in zip(indices, lengths):
        end = i + size
        if types[index] == b"BSShaderTextureSet":
            num = u(blob, i)
            i += 4
            block = p(num) + b"".join(sized(remap(read())) for _ in range(num))
        else:
            block = blob[i:end]
            i = end
        assert i == end and i <= len(blob)
        blocks.append(block)
    return (
        header
        + b"".join(p(len(x)) for x in blocks)
        + p(n)
        + p(max(map(len, strings), default=0))
        + b"".join(sized(x) for x in strings)
        + p(0)
        + b"".join(blocks)
        + blob[i:]
    )


class Appearance:
    def __init__(self, inputs=None):
        self.files = {}
        self.tables = {}
        self.bsa = {}
        self.inputs = inputs
        if inputs is None and CACHE.exists():
            return
        lines = (PROFILE / "modlist.txt").read_text("utf-8-sig").splitlines()
        # Fester remains an offline input even after it is unchecked in MO2.
        (self.face,) = [
            MO / "mods" / l[1:]
            for l in lines
            if "无精灵耳" in l and (MO / "mods" / l[1:] / SOURCE).is_file()
        ]
        self.dirs = [MO / "overwrite"] + [
            MO / "mods" / l[1:]
            for l in lines
            if l.startswith("+") and not l.endswith("SeranaNocturne")
        ]

    def read(self, path):
        key = path.lower().replace("\\", "/")
        if self.inputs is None:
            if not CACHE.is_file():
                raise FileNotFoundError(
                    "Run python source/appearance.py to extract the private input package first"
                )
            with ZipFile(CACHE) as cache:
                return cache.read(key)
        if key not in self.inputs:
            self.inputs[key] = self.source(path)
        return self.inputs[key]

    def source(self, path):
        path = path.lower()
        if (
            path.startswith(
                (
                    "textures\\body\\",
                    "textures\\eyes\\",
                    "textures\\brow\\",
                    "meshes\\headpart\\",
                    "textures\\actors\\character\\facegendata",
                    "meshes\\actors\\character\\facegendata",
                )
            )
            or path == "fester.esp"
        ):
            return (self.face / path).read_bytes()
        if path.startswith(("meshes\\[witchymeshes]", "textures\\[witchytextures]")):
            sys.path.insert(
                0, str(Path(__file__).resolve().parents[2] / "arcane-arsenal/source")
            )
            import bsa_reference

            key = path.replace("\\", "/")
            if not self.bsa:
                for d in self.dirs:
                    for arch in d.glob("*Fashion Cloudy Bling*.bsa"):
                        for entry in bsa_reference.entries(arch):
                            self.bsa.setdefault(entry, arch)
            return bsa_reference.extract(self.bsa[key], key)
        for d in self.dirs:
            if (d / path).is_file():
                return (d / path).read_bytes()
        raise FileNotFoundError(path)

    def table(self, name):
        if name not in self.tables:
            self.tables[name] = {
                j: (t, flags, list(fields(b)))
                for t, j, flags, b in records(self.read(name))
            }
        return self.tables[name]

    def copy(self, root, name):
        name = name.lower().replace("/", "\\")
        assert ":" not in name and ".." not in name and not name.startswith("\\")
        if root == "textures" and name.startswith(
            ("cubemaps\\", "actors\\character\\mouth\\")
        ):
            return name
        if root == "textures" and name.startswith("actors\\character\\female\\"):
            name = "body\\" + Path(name).name
        if name.startswith("actors\\character\\femalebrows\\"):
            name = "brow\\" + Path(name).name
        if name.startswith("actors\\character\\facegendata\\facetint\\"):
            name = TINT
        if root == "meshes" and name.startswith(
            (
                "armor\\imperial\\",
                "clothes\\",
                "dlc01\\",
                "actors\\character\\character assets\\male",
                "actors\\character\\character assets\\1stperson",
            )
        ):
            return name
        dest = name if name in (FACE, TINT) else PRIVATE + name
        path = root + "\\" + dest
        if path not in self.files:
            blob = self.read(root + "\\" + name)
            if name.endswith(".nif"):
                blob = nif(blob, self.rewrite)
                if name.endswith("_1.nif"):
                    self.copy(root, name[:-5] + "0.nif")
            if name.endswith(".xml"):
                ET.fromstring(blob)
            if name.endswith(".dds"):
                assert blob.startswith(b"DDS ")
            self.files[path] = blob
        return dest

    def rewrite(self, v):
        # The distributed outfits refer to absent optional BodySlide morph files.
        # No face expression TRI is removed. These tags belong to wearable meshes.
        if v == b"BODYTRI":
            return b"SNStaticShape"
        if not v.lower().endswith((b".dds", b".xml", b".tri")):
            return v
        path = v.decode().lower().replace("/", "\\").removeprefix("data\\")
        if path.endswith(".tri") and ("character assets" in path or "bdor" in path):
            return b""
        root = "textures" if path.endswith(".dds") else "meshes"
        return (root + "\\" + self.copy(root, path.removeprefix(root + "\\"))).encode()

    def resource(self, k, v):
        if k.startswith("TX0") and v.lower().endswith(b".dds\0"):
            return z(self.copy("textures", v[:-1].decode()))
        if k in ("MODL", "MOD2", "MOD3", "MOD4", "MOD5", "NAM1") and v.lower().endswith(
            (b".nif\0", b".tri\0")
        ):
            return z(self.copy("meshes", v[:-1].decode()))
        return v

    def write(self, out):
        for name, blob in self.files.items():
            out.writestr(name.replace("\\", "/"), blob)

    def add(self, groups):
        def put(t, j, items, flags=0):
            groups[t].append(
                record(
                    t, j, flags, b"".join(sub(k, self.resource(k, v)) for k, v in items)
                )
            )

        beauty = self.table(SOURCE)
        self.copy("meshes", FACE)
        self.copy("textures", TINT)
        model = self.copy("meshes", bellaw.MODEL)
        keys = ["meshes\\" + path for path in (model, FACE)]
        self.files.pop("meshes\\" + PRIVATE + r"yundao_hdt\hair\bella.xml")
        imported = bellaw.import_hair(*(self.files[k] for k in keys))
        self.files.update(zip(keys, imported))
        # Each shape is an extra head part sharing one mesh. Keep the
        # non-playable parent hair ID already referenced by Serana.
        hair = [
            ("EDID", z("SNBellaw")),
            ("FULL", z("Bellaw")),
            ("DATA", b"\x04"),
            ("PNAM", p(3)),
        ]
        races = dict(beauty[0x4029014][2])["RNAM"]
        for index, name in enumerate(bellaw.PARTS.values(), 2):
            hair.append(("HNAM", p(HAIR + index)))
            put(
                "HDPT",
                HAIR + index,
                [
                    ("EDID", z(name)),
                    ("MODL", z(bellaw.MODEL)),
                    ("DATA", b"\x0c"),
                    ("PNAM", p(0)),
                    ("RNAM", races),
                ],
            )
        put("HDPT", HAIR, hair + [("RNAM", races)])
        for old, new in {**SKIN, HOOD: HOOD}.items():
            if new == HAIR:
                continue
            t, flags, items = beauty[old]
            result = []
            for k, v in items:
                if old == HOOD and k == "MODL":
                    continue
                if old == 0x04000804 and k == "MODL" and v == p(WIG):
                    continue
                if k == "BOD2" and old in (HOOD, 0x04000804):
                    # Keep Dawnguard's scripted hood form, without covering the hair.
                    v = p(u(v) & ~2) + v[4:]
                if k == "EDID" and t != "HDPT" and old in SKIN:
                    v = z("SNBeauty" + str(new & 0xFFF))
                if t == "ARMA" and k == "MODL" and u(v) >> 24 == 3:
                    continue
                if k in ("MODL", "NAM1") and len(v) == 4 and u(v) in SKIN:
                    v = p(SKIN[u(v)])
                result.append((k, v))
            put(t, new, result, flags)
        # Start from Dawnguard. Never inherit the replacer's VMAD, combat stats, perks or relationship.
        look = beauty[ACTOR][2]
        actor = []
        for k, v in vanilla():
            if k == "PNAM":
                break
            if k in ("FULL", "SHRT"):
                v = z("瑟拉娜")
            if k == "PRKZ":
                actor.extend(
                    [("WNAM", p(SKIN[0x4000804])), ("ANAM", p(SKIN[0x4000804]))]
                )
            actor.append((k, v))
        start = next(i for i, (k, v) in enumerate(look) if k == "PNAM")
        for k, v in look[start:]:
            if k == "PNAM" and u(v) in SKIN:
                v = p(SKIN[u(v)])
            if k == "DOFT":
                v = p(DEFAULT)
            actor.append((k, v))
        put("NPC_", ACTOR, actor)
        for index, (name, ed, slot, title) in enumerate(GEAR):
            table = self.table(name)
            (j,) = [
                j
                for j, (t, _, items) in table.items()
                if t == "ARMO" and dict(items)["EDID"] == z(ed)
            ]
            items = table[j][2]
            assert u(dict(items)["BOD2"]) == 1 << (slot - 30)
            (aa,) = [u(v) for k, v in items if k == "MODL"]
            mapping = {j: LOCAL + 0x820 + index, aa: LOCAL + 0x830 + index}
            if name == LUX:
                mapping.update(SHOES)
            for old, new in mapping.items():
                t, flags, items = table[old]
                result = []
                for k, v in items:
                    if k == "EDID":
                        v = z(f"SNApparel{new&0xfff:X}")
                    if k == "FULL":
                        v = z(title)
                    if k == "MODL":
                        if t == "ARMA":
                            continue
                        v = p(mapping[u(v)])
                    if k in ("MO3S", "MO4S"):
                        for a, b in SHOES.items():
                            assert v.count(p(a)) == 1
                            v = v.replace(p(a), p(b))
                    if name == QT and (
                        k in ("MOD2", "MO2T")
                        or t == "ARMA"
                        and k in ("MOD4", "MO4T", "MOD5", "MO5T")
                    ):
                        continue
                    result.append((k, v))
                if t == "ARMA":
                    at = next(
                        (n for n, (k, _) in enumerate(result) if k in ("SNDD", "ONAM")),
                        len(result),
                    )
                    result[at:at] = [("MODL", p(r)) for r in (NORD, CURED, 0x88794)]
                put(t, new, result, flags)
        for j, ed, slots in [
            (DEFAULT, "SNFirefly", (0, 1, 2, 3)),
            (SECOND, "SNBlossom", (4, 5, 2, 3)),
        ]:
            put(
                "OTFT",
                j,
                [
                    ("EDID", z(ed)),
                    ("INAM", b"".join(p(LOCAL + 0x820 + i) for i in slots)),
                ],
            )


def extract():
    # This archive stays in ignored local build storage. No other mod is a runtime dependency.
    inputs = {}
    a = Appearance(inputs)
    a.add(defaultdict(list))
    tmp = CACHE.with_suffix(".partial")
    CACHE.parent.mkdir(exist_ok=True)
    with ZipFile(tmp, "w") as dest:
        for key, b in inputs.items():
            dest.writestr(key, b)
    with ZipFile(tmp) as test:
        assert test.testzip() is None
    tmp.replace(CACHE)
    print(len(inputs), "local inputs saved to", CACHE)


def forward(data):
    # Same master order as the main ESP, followed by the main ESP itself.
    # Its 03xxxxxx references therefore keep pointing to the original records.
    from build import MASTERS, ORDER, plugin

    groups = {k: [] for k in ORDER}
    for t, j, flags, b in records(data):
        if j in (ACTOR, HOOD):
            groups[t].append(record(t, j, flags, b))
    return plugin(groups, [*MASTERS, "SeranaNocturne.esp"])


def check(src):
    content = {x.lower(): x for x in src.namelist()}
    rows = {
        j: (t, list(fields(b)))
        for t, j, _, b in records(src.read("SeranaNocturne.esp"))
    }
    patch = {j: (t, list(fields(b))) for t, j, _, b in records(src.read(FORWARD))}
    assert patch.keys() == {0, ACTOR, HOOD}
    assert all(patch[j] == rows[j] for j in (ACTOR, HOOD))
    assert [v for k, v in patch[0][1] if k == "MAST"] == [
        v for k, v in rows[0][1] if k == "MAST"
    ] + [z("SeranaNocturne.esp")]
    actor = rows[ACTOR][1]
    assert dict(actor)["DOFT"] == p(DEFAULT)
    assert dict(actor)["WNAM"] == p(LOCAL + 0x814)
    preserve = {
        "VMAD",
        "ACBS",
        "VTCK",
        "RNAM",
        "SPLO",
        "PRKR",
        "CNTO",
        "PKID",
        "DNAM",
        "CRIF",
        "SNAM",
        "AIDT",
        "ZNAM",
    }
    base = vanilla()
    assert [(k, v) for k, v in actor if k in preserve] == [
        (k, v) for k, v in base if k in preserve
    ]
    assert [v for k, v in rows[0][1] if k == "MAST"] == list(
        map(z, ["Skyrim.esm", "Update.esm", "Dawnguard.esm"])
    )
    assert ("PNAM", p(HAIR)) in actor and rows[HAIR][0] == "HDPT"
    assert dict(rows[HAIR][1])["PNAM"] == p(3)
    assert LOCAL + 0x813 not in rows and 0x0200E69F not in rows
    assert "MODL" not in dict(rows[HOOD][1])
    for j in (HOOD, LOCAL + 0x814):
        assert not u(dict(rows[j][1])["BOD2"]) & 2
    assert ("MODL", p(LOCAL + 0x813)) not in rows[LOCAL + 0x814][1]
    parts = [u(v) for k, v in rows[HAIR][1] if k == "HNAM"]
    assert len(parts) == len(bellaw.PARTS)
    for j, name in zip(parts, bellaw.PARTS.values()):
        kind, fields_list = rows[j]
        part = dict(fields_list)
        assert kind == "HDPT" and part["EDID"] == z(name) and part["DATA"] == b"\x0c"
        assert part["MODL"] == z(PRIVATE + bellaw.MODEL)
    for outfit, expected in [(DEFAULT, [0, 1, 2, 3]), (SECOND, [4, 5, 2, 3])]:
        pieces = st.unpack("<4I", dict(rows[outfit][1])["INAM"])
        assert pieces == tuple(LOCAL + 0x820 + i for i in expected)
        mask = 0
        for j in pieces:
            armo = dict(rows[j][1])
            bits = u(armo["BOD2"])
            assert bits and not (mask & bits)
            mask |= bits
            aa = rows[u(armo["MODL"])][1]
            assert u(dict(aa)["BOD2"]) & bits == bits
            assert dict(aa)["MOD3"]
            assert {NORD, CURED} <= {u(v) for k, v in aa if k == "MODL"}
    prefix = PRIVATE.replace("\\", "/")

    def exists(path):
        path = path.lower().replace("\\", "/")
        if prefix in path or "facegendata" in path:
            assert path in content, path

    for t, items in rows.values():
        if t not in ("ARMA", "ARMO", "TXST", "HDPT"):
            continue
        for k, v in items:
            if v.lower().endswith((b".nif\0", b".tri\0", b".dds\0")):
                exists(
                    ("textures/" if k.startswith("TX") else "meshes/") + v[:-1].decode()
                )
    face = "meshes/" + FACE.replace("\\", "/")
    tint = "textures/" + TINT.replace("\\", "/")
    assert face in content and tint in content
    assert not any(path.startswith("meshes/" + prefix + "hair/") for path in content)

    def asset(path):
        return src.read(content[("meshes/" + path).replace("\\", "/")])

    bellaw.check(asset(PRIVATE + bellaw.MODEL), asset(FACE), PRIVATE)
    meshes = 0
    for path, actual in content.items():
        if prefix not in path and path not in (face, tint):
            continue
        b = src.read(actual)
        if path.endswith(".nif"):
            meshes += 1
            refs = []
            assert nif(b, lambda v: refs.append(v) or v) == b
            for v in refs:
                if v.lower().endswith((b".xml", b".dds", b".tri")):
                    ref = v.decode().replace("\\", "/").lower()
                    assert ref in content or ref.startswith(
                        ("textures/cubemaps/", "textures/actors/character/mouth/")
                    ), ref
            if path == face:
                assert tint.encode().replace(b"/", b"\\") in refs
        if path.endswith(".dds"):
            assert b.startswith(b"DDS ") and len(b) > 128
        if path.endswith(".xml"):
            ET.fromstring(b)
    print(
        "Checked",
        meshes,
        "appearance meshes, FaceGen, two outfits, race coverage and Dawnguard actor data",
    )


if __name__ == "__main__":
    extract()
