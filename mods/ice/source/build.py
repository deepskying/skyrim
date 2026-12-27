"""Build the local BingShuang follower and optional PostHalloween bridge from verified local inputs."""

import argparse
import hashlib
import json
import re
import struct as st
import tempfile
import time
import zipfile
import zlib
from collections import defaultdict
from contextlib import contextmanager
from pathlib import Path

import frost
import ice_models

ROOT = Path(__file__).resolve().parents[1]
DLL = Path("SKSE/Plugins/BingShuang.dll")
BINARY = ROOT / "native/build/windows/x64/release/BingShuang.dll"
CONFIG = json.loads((ROOT / "data/follower.json").read_text("utf8"))
VERSION = CONFIG["version"]
HAIR_RGB = tuple(CONFIG["hair_rgb"])
SKIN_TINT = tuple(CONFIG["skin_tint"])
ARCHIVE = ROOT / "assets/inputs.zip"
MANIFEST = ROOT / "assets/inputs.json"
LOOK = {"eyes15.dds": "iris.dds", "00000805.dds": "tint.dds"}
DISPLAY_NAME = CONFIG["display_name"]
BASE = "PostHalloween_Followers.esp"
PLUGIN = "BingShuang.esp"
BRIDGE = "BingShuang - PostHalloween.esp"
MASTERS = ["Skyrim.esm", "Dawnguard.esm", "Dragonborn.esm"]
LOCAL = 0x03000000
NORD_RACE = 0x13746
CELL = 0x16BDF
KEEP = {
    0x805,
    0x817,
    0x818,
    0x819,
    0x836,
    0x84A,
    0x85A,
    0x85B,
    0x85C,
    *range(0x865, 0x86B),
    0x86D,
    0x871,
    0x875,
    0x878,
    0x87C,
    0x87D,
    0x88B,
    0x88C,
    0x88D,
    0x898,
    0x89D,
}
# Stable equipment IDs, paired ARMA at +0x10.
GEAR = {
    0x900: ("QianTuCollection.esp", "hujia388", 32),
    0x901: ("QianTuCollection.esp", "hujia388shou", 33),
    0x902: ("Luxury Collection.esp", "Delirium01", 37),
    0x903: ("SSE [Witchy] Accessory Pack Extravaganza.esp", "halo3b", 42),
    0x904: ("YunDao_Hdt_Hair.esp", "YunDaoA_Angelw", 31),
}
HD = {
    b"aaaFemaleHeadNord_SY": b"BingShuangHead",
    b"aabbCF_Hair_SY": b"BingShuangHair",
    b"aabbCF_HairLine_SY": b"BingShuangHairline",
}
ORDER = [
    "TXST",
    "HDPT",
    "RACE",
    "MGEF",
    "SPEL",
    "ARMO",
    "NPC_",
    "CELL",
    "FLST",
    "ARMA",
    "SHOU",
    "RELA",
    "OTFT",
    "CLFM",
]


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
    count = sum(1 for _ in records(body)) + sum(bool(groups[t]) for t in ORDER) + 4
    h = sub(
        "HEDR", st.pack("<fII", 1.7, count, max(frost.FORMS) + 1 if masters == MASTERS else 0x930)
    ) + sub("CNAM", z("BingShuang"))
    for m in masters:
        h += sub("MAST", z(m)) + sub("DATA", bytes(8))
    return record("TES4", 0, 0x200, h) + body


def cell(cell_record, actor, persistent):
    children = group(p(CELL), 6, group(p(CELL), 8 if persistent else 9, actor))
    return group(p(1), 2, group(p(5), 3, cell_record + children))


def resource_path(name):
    return name.replace("\\", "/").lower()


def private_path(name):
    return re.sub(r"(?i)\bsooyeon\b", "bingshuang", name)


def offline_reader(archive):
    manifest = json.loads(MANIFEST.read_text("utf8"))
    if sorted(archive.namelist()) != sorted(manifest):
        raise ValueError("Resource archive does not match assets/inputs.json")

    def read(name):
        key = resource_path(name)
        data = archive.read(key)
        if hashlib.sha256(data).hexdigest() != manifest[key]:
            raise ValueError(f"Invalid SHA-256 for {key}")
        return data

    return read


class Assets:
    def __init__(self, read, out):
        self.read = read
        self.out = out
        self.files = {}

    def copy(self, src, dst):
        assert not Path(dst).is_absolute() and ".." not in Path(dst).parts
        if dst.lower() in self.files:
            assert self.files[dst.lower()].lower() == src.lower(), (src, dst)
            return
        self.files[dst.lower()] = src
        target = self.out / dst
        target.parent.mkdir(parents=True, exist_ok=True)
        if src.lower().endswith(".nif"):
            target.write_bytes(self.nif(self.read(src), target.name.lower()))
        elif target.name.lower() in LOOK:
            target.write_bytes(
                (ROOT / "appearance" / LOOK[target.name.lower()]).read_bytes()
            )
        else:
            target.write_bytes(self.read(src))

    def texture(self, name):
        name = name.lower()
        if name.startswith("cubemaps\\"):
            return name
        if name.startswith(
            ("actors\\character\\female\\", "actors\\character\\enhanced\\female\\")
        ):
            name = "actors\\character\\sooyeon\\" + Path(name).name
        if name.startswith("sghairs\\"):
            name = "actors\\character\\sooyeon\\hair\\" + Path(name).name
        if name.startswith("actors\\character\\facegendata\\"):
            return name.replace(BASE.lower(), PLUGIN)
        dst = "bingshuang\\" + private_path(name)
        self.copy("textures\\" + name, "textures\\" + dst)
        return dst

    def mesh(self, name):
        if name.lower().startswith(
            (
                "actors\\character\\character assets\\",
                "actors\\character\\default",
                "actors\\character\\upperbody",
                "armor\\imperial\\",
            )
        ):
            return name
        dst = "bingshuang\\" + private_path(name)
        self.copy("meshes\\" + name, "meshes\\" + dst)
        if name.lower().endswith("_1.nif"):
            self.copy("meshes\\" + name[:-5] + "0.nif", "meshes\\" + dst[:-5] + "0.nif")
        return dst

    def path(self, s):
        low = s.lower()
        if low == b"actors\\character\\character assets\\femalehands.tri":
            return self.mesh("actors\\character\\SooYeon\\femalehands.tri").encode()
        if low.endswith(b".xml") and low.startswith(b"meshes\\"):
            name = s.decode()
            dst = "meshes\\bingshuang\\" + name[7:]
            self.copy(name, dst)
            return dst.encode()
        if low.endswith(b".dds"):
            prefix = b"data\\" if low.startswith(b"data\\") else b""
            name = s[len(prefix) :]
            assert name.lower().startswith(b"textures\\"), s
            return prefix + b"textures\\" + self.texture(name[9:].decode()).encode()
        return HD.get(s, s)

    def nif(self, b, filename):
        # Retain original BS 83/100 geometry and skin data. Rebuild only length-prefixed paths.
        i = b.index(b"\n") + 1
        version, endian, user, count, stream = st.unpack_from("<IBIII", b, i)
        assert (version, endian, user) == (0x14020007, 1, 12) and stream in (83, 100)
        i += 17
        for _ in range(3):
            i += 1 + b[i]
        nt = st.unpack_from("<H", b, i)[0]
        i += 2

        def string():
            nonlocal i
            n = u(b, i)
            i += 4 + n
            return b[i - n : i]

        def sized(s):
            return p(len(s)) + s

        types = [string() for _ in range(nt)]
        indices = st.unpack_from("<" + "H" * count, b, i)
        i += count * 2
        head = b[:i]
        sizes = st.unpack_from("<" + "I" * count, b, i)
        i += count * 4
        ns = u(b, i)
        i += 8
        strings = [self.path(string()) for _ in range(ns)]
        assert u(b, i) == 0
        i += 4
        blocks = []
        hair_count = 0
        for index, n in zip(indices, sizes):
            if types[index] == b"BSShaderTextureSet":
                end = i + n
                size = u(b, i)
                i += 4
                block = p(size) + b"".join(
                    sized(self.path(string())) for _ in range(size)
                )
                assert i == end
            else:
                block = b[i : i + n]
                i += n
            # BS 100 hair tint is the final RGB triplet. FaceGen's fourth hair shader is the brow.
            if (
                filename in ("00000805.nif", "angelw.nif")
                and types[index] == b"BSLightingShaderProperty"
                and u(block) == 6
            ):
                assert stream == 100 and len(block) == 112
                hair_count += 1
                rgb = (
                    (79, 87, 103)
                    if filename == "00000805.nif" and hair_count == 4
                    else HAIR_RGB
                )
                block = block[:-12] + st.pack("<3f", *(c / 255 for c in rgb))
            blocks.append(block)
        assert hair_count == {"00000805.nif": 4, "angelw.nif": 2}.get(filename, 0)
        assert i <= len(b)
        return (
            head
            + b"".join(p(len(x)) for x in blocks)
            + p(ns)
            + p(max(map(len, strings), default=0))
            + b"".join(sized(s) for s in strings)
            + p(0)
            + b"".join(blocks)
            + b[i:]
        )

    def resource(self, k, v):
        if k.startswith("TX0") and v.lower().endswith(b".dds\0"):
            return z(self.texture(v[:-1].decode()))
        if k in (
            "MODL",
            "MOD2",
            "MOD3",
            "MOD4",
            "MOD5",
            "ANAM",
            "NAM1",
        ) and v.lower().endswith((b".nif\0", b".tri\0")):
            return z(self.mesh(v[:-1].decode()))
        return v


def gear(assets, groups):
    for m, (name, ed, slot) in GEAR.items():
        source = list(records(assets.read(name)))
        t, j, flags, a = next(
            r for r in source if r[0] == "ARMO" and dict(fields(r[3]))["EDID"] == z(ed)
        )
        assert u(dict(fields(a))["BOD2"]) == 1 << (slot - 30)
        (aa,) = [u(v) for k, v in fields(a) if k == "MODL"]
        mapped = {j: m, aa: m + 0x10}
        if m == 0x902:
            mapped.update({0x100093E: 0x920, 0x100093F: 0x921})
        for t, j, flags, a in source:
            if j not in mapped:
                continue
            dest = mapped[j]
            result = []
            for k, v in fields(a):
                if k == "EDID":
                    v = z(f"BingShuang_{ed}_{t}_{dest:X}")
                if k == "MODL":
                    if t == "ARMO":
                        v = p(LOCAL + m + 0x10)
                    else:
                        continue
                if k in ("MO3S", "MO4S"):
                    for old, new in [(0x100093E, 0x920), (0x100093F, 0x921)]:
                        assert v.count(p(old)) == 1
                        v = v.replace(p(old), p(LOCAL + new))
                # The original collection uses unrelated male display meshes.
                if b"byj\\" in a.lower() and (
                    k in ("MOD2", "MO2T") or (t == "ARMA" and k in ("MOD4", "MO4T"))
                ):
                    continue
                if t == "ARMA" and k == "RNAM":
                    v = p(LOCAL + 0x871)
                if t == "ARMO" and k == "FULL" and m in (0x900, 0x901):
                    v = z("星河弥光袍" if m == 0x900 else "星河弥光袍手套")
                result.append((k, assets.resource(k, v)))
            if t == "ARMA":
                # Additional races follow skin textures and precede sounds/art.
                pos = next(
                    (i for i, (k, _) in enumerate(result) if k in ("SNDD", "ONAM")),
                    len(result),
                )
                result.insert(pos, ("MODL", p(NORD_RACE)))
            payload = b"".join(sub(k, v) for k, v in result)
            groups[t].append(record(t, LOCAL + dest, flags, payload))


def build(read, out):
    assets = Assets(read, out)
    original = list(records(assets.read(BASE)))
    assert [v for k, v in fields(original[0][3]) if k == "MAST"] == list(
        map(z, MASTERS)
    )
    groups = defaultdict(list)
    bridge = defaultdict(list)
    gear(assets, groups)
    frost.emit(groups, LOCAL, record, sub, p, z)
    cell_record = next(record(*r) for r in original if r[:2] == ("CELL", CELL))
    for t, j, flags, a in original:
        m = j - LOCAL
        if m not in KEEP:
            continue
        if t == "ACHR":
            assert not flags and u(dict(fields(a))["NAME"]) & 0xFFFFFF == 0x805
            position = sub("DATA", dict(fields(a))["DATA"])
            ref = record(
                t,
                j,
                0x400,
                sub("EDID", z("BingShuangRef"))
                + sub("NAME", p(LOCAL + 0x805))
                + position,
            )
            groups["CELL"].append(cell(cell_record, ref, True))
            disabled = record(t, j, 0x800, sub("NAME", p(LOCAL + 0x805)) + position)
            bridge["CELL"].append(cell(cell_record, disabled, False))
            continue
        data = b""
        for k, v in fields(a):
            if m == 0x805:
                if k == "SPLO":
                    continue
                if k == "SPCT":
                    data += sub(k, p(len(frost.SKILLS))) + b"".join(
                        sub("SPLO", p(LOCAL + i)) for i in frost.SKILLS
                    )
                    continue
                if k == "ACBS":
                    # Base magicka plus the offset can fund one complete opening rotation.
                    v = (
                        v[:4]
                        + st.pack("<h", max(250, st.unpack_from("<h", v, 4)[0]))
                        + v[6:]
                    )
            if k == "EDID":
                key = v[:-1]
                value = {
                    0x805: b"BingShuang",
                    0x86D: b"BingShuangDefaultOutfit",
                    0x871: b"BingShuangCustomRace",
                }.get(m, HD.get(key, f"BingShuang_{t}_{m:X}".encode()))
                v = value + b"\0"
            if m == 0x805 and k in ("FULL", "SHRT"):
                v = z(DISPLAY_NAME)
            if m == 0x805 and k == "QNAM":
                v = st.pack("<3f", *SKIN_TINT)
            if m == 0x89D and k == "CNAM":
                v = bytes(HAIR_RGB) + v[3:]
            if t == "OTFT" and k == "INAM":
                v = b"".join(p(LOCAL + x) for x in GEAR)
            elif t == "FLST" and k == "LNAM" and u(v) & 0xFFFFFF == 0x872:
                continue  # second follower's custom race
            else:
                # The source has both 03 and legacy 04 self prefixes. Only remap known references.
                offset = 4 if (t, k) == ("SHOU", "SNAM") else 0
                if (
                    len(v) >= offset + 4
                    and u(v, offset) >> 24 == 4
                    and u(v, offset) & 0xFFFFFF in KEEP
                ):
                    assert k in [
                        "RNAM",
                        "SPLO",
                        "WNAM",
                        "ATKR",
                        "PNAM",
                        "DOFT",
                        "NAM1",
                        "MODL",
                        "LNAM",
                        "TNAM",
                        "HNAM",
                        "DATA",
                        "SNAM",
                        "EFID",
                    ]
                    v = (
                        v[:offset]
                        + p(LOCAL + (u(v, offset) & 0xFFFFFF))
                        + v[offset + 4 :]
                    )
            data += sub(k, assets.resource(k, v))
        groups[t].append(record(t, j, flags, data))
    for root, kind, ext in [
        ("meshes", "facegeom", "nif"),
        ("textures", "facetint", "dds"),
    ]:
        name = f"{root}\\actors\\character\\FaceGenData\\{kind}\\{BASE}\\00000805.{ext}"
        assets.copy(name, name.replace(BASE, PLUGIN))
    main = plugin(groups, MASTERS)
    patch = plugin(bridge, MASTERS + [BASE])
    (out / PLUGIN).write_bytes(main)
    (out / BRIDGE).write_bytes(patch)
    if not BINARY.exists():
        raise FileNotFoundError("Compile native/BingShuang in release mode first")
    (out / DLL).parent.mkdir(parents=True, exist_ok=True)
    (out / DLL).write_bytes(BINARY.read_bytes())
    for rel, blob in ice_models.resources():
        (out / rel).parent.mkdir(parents=True, exist_ok=True)
        (out / rel).write_bytes(blob)
    verify(out)
    print(
        "Built",
        sum(p.is_file() for p in out.rglob("*")),
        "resources",
        sum(p.stat().st_size for p in out.rglob("*") if p.is_file()) // 1048576,
        "MiB",
    )


def verify(out, bridge_dir=None):
    b = (out / PLUGIN).read_bytes()
    rows = list(records(b))
    assert u(b, 8) == 0x200 and BASE.encode() not in b
    assert [v for k, v in fields(rows[0][3]) if k == "MAST"] == list(map(z, MASTERS))
    ids = {
        j - LOCAL: (t, flags, dict(fields(a))) for t, j, flags, a in rows if j >= LOCAL
    }
    expected = KEEP | set(GEAR) | {i + 16 for i in GEAR} | {0x920, 0x921} | frost.FORMS
    frost.verify(rows, ids, LOCAL, fields, u)
    assert (out / DLL).read_bytes() == BINARY.read_bytes()
    assert not (out / "meshes/BingShuang/Magic/Eye.nif").exists()
    for rel, blob in ice_models.resources():
        assert (out / rel).read_bytes() == blob, rel
    assert set(ids) == expected and len(rows) == len(expected) + 2
    assert all(ids[0x805][2][k] == z(DISPLAY_NAME) for k in ("FULL", "SHRT"))
    assert ids[0x805][2]["EDID"] == z("BingShuang")
    assert ids[0x805][2]["QNAM"] == st.pack("<3f", *SKIN_TINT)
    assert ids[0x89D][2]["CNAM"][:3] == bytes(HAIR_RGB)
    for dst, src in LOOK.items():
        (path,) = out.rglob(dst)
        assert path.read_bytes() == (ROOT / "appearance" / src).read_bytes()
    assert ids[0x898][2]["EDID"] == z("BingShuangRef")
    assert u(ids[0x805][2]["DOFT"]) == LOCAL + 0x86D
    assert ids[0x898][1] == 0x400 and u(ids[0x898][2]["NAME"]) == LOCAL + 0x805
    assert ids[0x86D][2]["INAM"] == b"".join(p(LOCAL + x) for x in GEAR)
    assert u(ids[0x805][2]["RNAM"]) == LOCAL + 0x871
    assert u(ids[0x871][2]["RNAM"]) == NORD_RACE
    for m in GEAR:
        assert u(ids[m][2]["MODL"]) == LOCAL + m + 16
        kind, _, addon = ids[m + 16]
        assert kind == "ARMA" and u(addon["RNAM"]) == LOCAL + 0x871
        assert u(addon["MODL"]) == NORD_RACE
        assert (out / "meshes" / addon["MOD3"][:-1].decode()).is_file()
    for t, j, flags, a in rows:
        for k, v in fields(a):
            for match in re.finditer(rb"[\x00-\xff][\x08-\x09]\x00\x04", v):
                assert u(match.group()) & 0xFFFFFF not in KEEP, (t, k, match.group())
            if v.lower().startswith(b"bingshuang\\"):
                root = "textures" if k.startswith("TX0") else "meshes"
                assert (out / root / v[:-1].decode()).is_file(), v
    for f in out.rglob("*.nif"):
        data = f.read_bytes()
        assert BASE.lower().encode() not in data.lower()
        for raw in re.findall(rb"(?i)bingshuang\\[ -~]+?\.tri", data):
            assert (out / "meshes" / raw.decode()).is_file(), raw
        for raw in re.findall(rb"(?i)(?:textures|meshes)\\[ -~]+?\.(?:dds|xml)", data):
            if b"\\cubemaps\\" not in raw.lower():
                assert (out / raw.decode()).is_file(), raw
    if bridge_dir is None and not (out / BRIDGE).exists():
        return
    r = list(records(((bridge_dir or out) / BRIDGE).read_bytes()))
    assert [v for k, v in fields(r[0][3]) if k == "MAST"] == list(
        map(z, MASTERS + [BASE])
    )
    assert len(r) == 3 and r[-1][:3] == ("ACHR", LOCAL + 0x898, 0x800)
    assert r[-1][3] == sub("NAME", p(LOCAL + 0x805)) + sub(
        "DATA", ids[0x898][2]["DATA"]
    )


@contextmanager
def workspace():
    dest = ROOT / "build"
    dest.mkdir(exist_ok=True)
    temp = tempfile.TemporaryDirectory(dir=dest)
    try:
        yield Path(temp.name)
    finally:
        # Windows file indexers can briefly hold new textures open.
        for retry in range(6):
            try:
                temp.cleanup()
                break
            except PermissionError:
                if retry == 5:
                    raise
                time.sleep(0.15 * (retry + 1))


def package():
    if not ARCHIVE.exists():
        raise SystemExit("Restore assets/inputs.zip or run source/capture.py first")
    dest = ROOT / "build"
    dest.mkdir(exist_ok=True)
    with workspace() as tmp:
        path = Path(tmp)
        with zipfile.ZipFile(ARCHIVE) as archive:
            build(offline_reader(archive), path)
        files = sorted(p for p in path.rglob("*") if p.is_file())
        for name, optional in [("BingShuang", False), ("PostHalloween-Bridge", True)]:
            target = dest / f"{name}-{VERSION}.zip"
            temp = path / target.name
            with zipfile.ZipFile(temp, "w") as archive:
                for f in files:
                    if (f.name == BRIDGE) == optional:
                        entry = zipfile.ZipInfo(f.relative_to(path).as_posix())
                        archive.writestr(
                            entry,
                            f.read_bytes(),
                            compress_type=zipfile.ZIP_DEFLATED,
                            compresslevel=2,
                        )
            temp.replace(target)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--verify", type=Path)
    parser.add_argument("--bridge", type=Path)
    args = parser.parse_args()
    if not __debug__:
        raise SystemExit("Run without -O to enable validation")
    if args.verify:
        verify(args.verify, args.bridge)
    else:
        package()
