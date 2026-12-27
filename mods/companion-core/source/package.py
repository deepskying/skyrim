"""Build the four MO2 packages from versioned chapter inputs. No live writes."""

import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
ICE = ROOT.parent / "ice"
SN = ROOT.parent / "serana-enhancement"
CS = ROOT.parent / "companion-stories"
sys.path.insert(0, str(ICE / "source"))
from build import fields, group, p, record, records, sub, u, z

GAME = Path.home() / "Desktop/games/+skyrim"
OUT = ROOT / "build"
CORE = "CompanionCore.esm"
NAMES = ["CompanionCore", "Ice", "SeranaNocturne", "CompanionStories"]
EXTRA = {
    "Ice.esp": CORE,
    "SeranaNocturne.esp": CORE,
    "CompanionStories.esp": "SeranaNocturne.esp",
    "CompanionStoriesClaw.esp": "SeranaNocturne.esp",
    "CompanionStoriesBlade.esp": "SeranaNocturne.esp",
}
CHAPTER_VERSIONS = ["1.2.0", "3.2.0", "1.2.0", "1.2.0"]
VERSIONS = CHAPTER_VERSIONS.copy()
VERSIONS[0] = "1.2.1"
VERSIONS[1] = "3.3.4"
VERSIONS[2] = "1.2.3"


def core():
    names = [
        "SceneOwner",
        "HomeChoiceA",
        "HomeChoiceB",
        "CollegeChoiceA",
        "CollegeChoiceB",
    ]
    names += [f"Memory{i}" for i in range(5, 17)]
    body = b"".join(
        record(
            "GLOB",
            0x1000800 + i,
            0,
            sub("EDID", z("CC" + name)) + sub("FNAM", b"f") + sub("FLTV", p(0)),
        )
        for i, name in enumerate(names)
    )
    h = sub("HEDR", struct.pack("<fII", 1.7, len(names) + 1, 0x811)) + sub(
        "CNAM", z("CompanionCore "+VERSIONS[0])
    )
    return record(
        "TES4", 0, 0x201, h + sub("MAST", z("Skyrim.esm")) + sub("DATA", bytes(8))
    ) + group(b"GLOB", 0, body)


def convert(name, raw):
    """Append a master only to audited three-master inputs. Never scan opaque assets."""
    extra = EXTRA.get(name)
    original = list(records(raw))
    masters = [v for k, v in fields(original[0][3]) if k == "MAST"]
    if extra:
        assert len(masters) == 3 and z(extra) not in masters
    owned = {i for _, i, _, _ in original if i >> 24 == len(masters)}

    def remap(i):
        return i + 0x1000000 if extra and i in owned else i

    def field(t, k, v):
        if k in ("MAST", "CNAM") and t == "TES4":
            return v.replace(b"BingShuang", b"Ice")
        if name == "Ice.esp" and t == "SCEN" and k == "LNAM":
            return p(1)
        if name == "Ice.esp" and t == "PACK" and k == "CNAM" and v == b"?":
            return bytes([1])
        if not extra:
            return v
        # Only these compound subrecords in the pinned inputs carry local references.
        slots = {
            "CTDA": [12],
            "CNTO": [0] if t == "QUST" else [],
            "INAM": range(0, len(v), 4) if t == "OTFT" else [],
            "MO3S": [13, 30],
            "MO4S": [18, 40],
            "SNAM": [4] if t == "SHOU" else [],
            "DATA": [0] if t == "RELA" else [],
        }
        offsets = (
            [0]
            if len(v) == 4
            and k
            in {
                "QNAM",
                "TPIC",
                "BNAM",
                "SNAM",
                "PNAM",
                "DATA",
                "EFID",
                "MODL",
                "SPLO",
                "RNAM",
                "NAM1",
                "TNAM",
                "HNAM",
                "WNAM",
                "VTCK",
                "ATKR",
                "PKID",
                "HCLF",
                "DOFT",
                "NAME",
                "ALFR",
                "LNAM",
                "TCLT",
                "ANAM",
                "INAM",
            }
            else slots.get(k, [])
        )
        for off in offsets:
            if off + 4 <= len(v) and u(v, off) in owned:
                v = v[:off] + p(remap(u(v, off))) + v[off + 4 :]
        assert not any(
            u(m[1]) in owned for m in re.finditer(rb"(?=(...\x03))", v, re.DOTALL)
        ), (name, t, k)
        return v

    def walk(start, end):
        result = bytearray()
        while start < end:
            typ, size, flags, i = struct.unpack_from("<4sIII", raw, start)
            if typ == b"GRUP":
                label = raw[start + 8 : start + 12]
                if i in (1, 6, 7, 8, 9, 10):
                    label = p(remap(u(label)))
                result += group(label, i, walk(start + 24, start + size))
                start += size
            else:
                assert not flags & 0x40000
                t = typ.decode()
                data = raw[start + 24 : start + 24 + size]
                body = b"".join(sub(k, field(t, k, v)) for k, v in fields(data))
                if name == "Ice.esp" and t == "SCEN":
                    tags = [k for k, v in fields(body)]
                    if tags[tags.index("PNAM") - 1] != "NEXT":
                        body = body.replace(
                            b"PNAM\x04\x00", sub("NEXT", b"") + b"PNAM\x04\x00", 1
                        )
                if t == "TES4" and extra:
                    body += sub("MAST", z(extra)) + sub("DATA", bytes(8))
                result += record(t, remap(i), flags, body)
                start += 24 + size
        assert start == end
        return bytes(result)

    return walk(0, len(raw))


def face(raw):
    """Change the SE FaceTint string and its BSShaderTextureSet block size together."""
    if b"bingshuang.esp" not in raw.lower():
        return raw
    pos = raw.index(b"\n") + 1 + 9
    count = u(raw, pos)
    pos += 8
    for _ in range(3):
        pos += 1 + raw[pos]
    types = struct.unpack_from("<H", raw, pos)[0]
    pos += 2
    for _ in range(types):
        pos += 4 + u(raw, pos)
    pos += 2 * count
    table = pos
    sizes = list(struct.unpack_from(f"<{count}I", raw, pos))
    pos += 4 * count
    strings = u(raw, pos)
    pos += 8
    for _ in range(strings):
        pos += 4 + u(raw, pos)
    assert u(raw, pos) == 0
    pos += 4
    hit = raw.lower().index(b"bingshuang.esp")
    for i, size in enumerate(sizes):
        if pos <= hit < pos + size:
            start = raw.rindex(b"\x00", pos, hit) - 3
            end = start + 4 + u(raw, start)
            old = raw[start + 4 : end]
            new = re.sub(b"BingShuang.esp", b"Ice.esp", old, flags=re.IGNORECASE)
            assert len(old) - len(new) == 7 and end <= pos + size
            sizes[i] -= 7
            out = (
                raw[:table]
                + struct.pack(f"<{count}I", *sizes)
                + raw[table + 4 * count : start]
                + p(len(new))
                + new
                + raw[end:]
            )
            assert b"bingshuang.esp" not in out.lower()
            return out
        pos += size
    raise ValueError("Unexpected FaceTint location")


def inputs(package, archive):
    with ZipFile(archive) as src:
        for item in src.namelist():
            if item.endswith(("/", ".dll", "BS00Bridge.pex")):
                continue
            if item.endswith("CSClawBridge.pex") and package != "CompanionCore":
                continue
            path = (
                item.replace("BingShuang.esp", "Ice.esp")
                .replace("BingShuangReturn", "IceReturn")
                .replace("BingShuangClaw", "IceClaw")
                .replace("BingShuang.seq", "Ice.seq")
            )
            data = src.read(item)
            if path.endswith(".esp"):
                data = convert(path, data)
            elif path.endswith(".nif"):
                data = face(data)
            elif path.endswith(".seq") and Path(path).stem + ".esp" in EXTRA:
                assert all(data[j] == 3 for j in range(3, len(data), 4))
                data = b"".join(
                    p(u(data, j) + 0x1000000) for j in range(0, len(data), 4)
                )
            dest = OUT / package / path
            dest.parent.mkdir(parents=True, exist_ok=True)
            assert not dest.exists(), dest
            dest.write_bytes(data)
            if path.startswith(
                (
                    "Sound/Voice/IceReturn.esp/BSIceVoice/",
                    "Sound/Voice/CompanionStories.esp/BSIceVoice/",
                )
            ):
                alias = dest.parent.parent / "FemaleYoungEager" / dest.name
                alias.parent.mkdir(exist_ok=True)
                shutil.copyfile(dest, alias)


def compile_script(path, package):
    ck = GAME / "TOOLS/+creation kit"
    scripts = OUT / package / "Scripts"
    scripts.mkdir(parents=True, exist_ok=True)
    inc = ";".join(
        map(
            str,
            [
                path.parent,
                ROOT / "scripts",
                GAME / "SkyrimSE/Data/Scripts",
                ck / "Data/Source/Scripts",
            ],
        )
    )
    subprocess.run(
        [
            ck / "Papyrus Compiler/PapyrusCompiler.exe",
            path.stem,
            "-i=" + inc,
            "-o=" + str(scripts),
            "-f=" + str(ck / "Data/Source/Scripts/TESV_Papyrus_Flags.flg"),
        ],
        check=True,
    )


PREVIOUS = ["1.1.0", "3.1.0", "1.1.1", "1.1.0"]
STORIES = [
    (1, CS / "build/Claw/BingShuangClaw-0.9.0.zip"),
    (2, CS / "build/Claw/SeranaNocturneClaw-0.9.0.zip"),
    (3, CS / "build/Claw/CompanionStoriesClaw-0.9.0.zip"),
    (3, CS / "build/Claw/CompanionStoriesBlade-0.9.0.zip"),
]


def story_build():
    """Keep unrelated role scripts and native binaries at their released versions."""
    VERSIONS[:] = CHAPTER_VERSIONS
    for name, version in zip(NAMES, PREVIOUS):
        dest = OUT / name
        with ZipFile(OUT / f"{name}-{version}.zip") as base:
            assert base.testzip() is None
            if dest.exists():
                assert dest.resolve().parent == OUT.resolve() and not dest.is_symlink()
                shutil.rmtree(dest)
            for path in base.namelist():
                if "Claw.esp" not in path and not path.endswith("Claw.seq"):
                    base.extract(path, dest)
    core_dir = OUT / NAMES[0]
    (core_dir / CORE).write_bytes(core())
    shutil.copyfile(
        CS / "native/build/windows/x64/release/CSClaw.dll",
        core_dir / "SKSE/Plugins/CSClaw.dll",
    )
    compile_script(CS / "source/CSClawBridge.psc", NAMES[0])
    for index, src in STORIES:
        inputs(NAMES[index], src)
    archives()


def build():
    for name in NAMES:
        dest = OUT / name
        if dest.exists():
            assert dest.resolve().parent == OUT.resolve() and not dest.is_symlink()
            shutil.rmtree(dest)
        (dest / "SKSE/Plugins/CompanionCore").mkdir(parents=True)
    (OUT / NAMES[0] / CORE).write_bytes(core())
    for name, src, dll, output in [
        (0, ROOT, "CompanionCore", "CompanionCore"),
        (0, CS, "CSClaw", "CSClaw"),
        (1, ICE, "BS00Native", "Ice"),
        (1, CS, "BSReturn", "IceReturn"),
        (2, SN, "SeranaNocturne", "SeranaNocturne"),
    ]:
        shutil.copyfile(
            src / f"native/build/windows/x64/release/{dll}.dll",
            OUT / NAMES[name] / f"SKSE/Plugins/{output}.dll",
        )
    for index, config in enumerate(
        [
            "actor Ice.esp 898 Ice\ntopics BSHome.esp 1500\ncamera BSHome.esp a00 804",
            "actor Dawnguard.esm 2b74 Serana",
            "topics BSCollege.esp 1500",
        ],
        1,
    ):
        (
            OUT / NAMES[index] / f"SKSE/Plugins/CompanionCore/{NAMES[index]}.cfg"
        ).write_text(config + "\n", encoding="ascii")
    compile_script(ROOT / "scripts/CompanionCore.psc", NAMES[0])
    compile_script(ICE / "source/IceBridge.psc", NAMES[1])
    compile_script(CS / "source/CSClawBridge.psc", NAMES[0])
    for index, src in [
        (1, ICE / "build/BingShuang-2.6.1.zip"),
        (1, ICE / "build/BingShuang-Home-3.0.0.zip"),
        (1, CS / "build/BingShuangReturn-0.4.1.zip"),
        (2, SN / "build/SeranaNocturne-1.1.4.zip"),
        (3, CS / "build/CompanionStories-0.4.1.zip"),
        (3, ICE / "build/BingShuang-College-2.0.0.zip"),
        *STORIES,
    ]:
        print(src, flush=True)
        inputs(NAMES[index], src)
    archives()


def archives(only=None):
    for package, version in zip(NAMES, VERSIONS):
        if only and package != only:
            continue
        with ZipFile(
            OUT / f"{package}-{version}.zip", "w", ZIP_DEFLATED, compresslevel=2
        ) as archive:
            for path in sorted((OUT / package).rglob("*")):
                if path.is_file():
                    archive.write(path, path.relative_to(OUT / package))
        print(package, len(archive.filelist), flush=True)


if __name__ == "__main__":
    if sys.argv[1:] == ["--stories"]:
        story_build()
    else:
        build()
