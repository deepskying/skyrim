"""Set white hair in the installed dev companions. Dry run unless --apply."""

import argparse
from datetime import datetime
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SN = ROOT.parent / "serana-enhancement"
sys.path[:0] = [str(SN / d) for d in ("source", "build/lib", "build")]
from appearance import MO, PROFILE, FORWARD
from build import fields, records, sub, record, group, u, p, z
from hair_mesh import parse

__version__ = "1.1.0"
WHITE = bytes.fromhex("ffffff00")
COLOR = 0x04000969
SERANA = 0x02002B6C


def plugin(raw, name):
    assert raw[24:30] == b"HEDR\x0c\0"
    masters = [v for k, v in fields(raw[24 : 24 + u(raw, 4)]) if k == "MAST"]
    data = {j: (t, b) for t, j, _, b in records(raw)}

    def change(j, kind, key, old, new):
        t, b = data[j]
        assert t == kind and raw.count(b) == 1
        current = dict(fields(b))[key]
        assert current in (old, new) and b.count(sub(key, current)) == 1
        return raw.replace(b, b.replace(sub(key, current), sub(key, new)))

    if name == "Ice.esp":
        assert masters == list(
            map(
                z,
                ["Skyrim.esm", "Dawnguard.esm", "Dragonborn.esm", "CompanionCore.esm"],
            )
        )
        assert dict(fields(data[0x04000805][1]))["HCLF"] == p(0x0400089D)
        assert dict(fields(data[0x0400089D][1]))["EDID"] == z("BingShuang_CLFM_89D")
        return change(0x0400089D, "CLFM", "CNAM", bytes.fromhex("b3cef400"), WHITE)

    forward = name == FORWARD
    assert masters == list(
        map(
            z,
            [
                "Skyrim.esm",
                "Update.esm",
                "Dawnguard.esm",
                "SeranaNocturne.esp" if forward else "CompanionCore.esm",
            ],
        )
    )
    if not forward:
        body = (
            sub("EDID", z("SNHairWhitePrivate"))
            + sub("CNAM", WHITE)
            + sub("FNAM", p(0))
        )
        if COLOR in data:
            assert data[COLOR] == ("CLFM", body)
        else:
            assert all(t != "CLFM" for t, _ in data.values())
            raw = (
                raw[:34]
                + p(u(raw, 34) + 2)
                + raw[38:]
                + group(b"CLFM", 0, record("CLFM", COLOR, 0, body))
            )
    return change(
        SERANA, "NPC_", "HCLF", p(0xF7565), p(COLOR - 0x01000000 if forward else COLOR)
    )


def mesh(raw, face=False):
    m = parse(raw)
    shaders = {
        i
        for i, (t, b) in enumerate(zip(m.types, m.blocks))
        if t == b"BSLightingShaderProperty" and u(b) == 6
    }
    assert shaders
    if face:
        # The fourth tint shader controls eyebrows.
        names = {b"BingShuangHair", b"BingShuangHairline", b"aabbCF_HairLine01_SY"}
        hair = {
            u(b, 92)
            for t, b in zip(m.types, m.blocks)
            if t == b"BSDynamicTriShape" and m.names[u(b)] in names
        }
        assert len(hair) == 3 and hair < shaders
        shaders = hair
    for i in shaders:
        b = m.blocks[i]
        assert len(b) == 112
        m.blocks[i] = b[:-12] + struct.pack("<3f", 1, 1, 1)
    return m.encode()


def targets():
    dirs = [
        MO / "mods" / x[1:]
        for x in (PROFILE / "modlist.txt").read_text("utf-8-sig").splitlines()
        if x.startswith("+")
    ]
    (ice,) = [d for d in dirs if (d / "Ice.esp").exists()]
    (sn,) = [d for d in dirs if (d / "SeranaNocturne.esp").exists()]
    for path in (ice / "Ice.esp", sn / "SeranaNocturne.esp", sn / FORWARD):
        yield path, plugin(path.read_bytes(), path.name)
    face = ice / "meshes/actors/character/FaceGenData/facegeom/Ice.esp/00000805.nif"
    yield face, mesh(face.read_bytes(), True)
    files = [
        ice / "meshes/bingshuang/YunDao_Hdt/Hair/Angelw.nif",
        sn / "meshes/serananocturne/appearance/yundao_hdt/hair/bellaw.nif",
    ]
    for suffix, prefix, n in (
        ("BSHairWardrobe", "bingshuang", 28),
        ("SNHairWardrobe", "serananocturne", 27),
    ):
        (folder,) = [d for d in dirs if (d / (suffix + ".esp")).is_file()]
        wigs = list((folder / "meshes" / prefix / "wardrobe").rglob("*.nif"))
        assert len(wigs) == n
        files.extend(wigs)
    for path in files:
        yield path, mesh(path.read_bytes())


def main():
    if not __debug__:
        raise RuntimeError("Run without -O for validation")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    plan = dict(targets())
    changes = {path: new for path, new in plan.items() if path.read_bytes() != new}
    print(f"Checked {len(plan)}, changes {len(changes)}")
    if not args.apply or not changes:
        return
    assert (
        b"skyrimse.exe"
        not in subprocess.check_output(
            ["tasklist", "/FI", "IMAGENAME eq SkyrimSE.exe"]
        ).lower()
    )
    backup = ROOT / "build" / datetime.now().strftime("white-hair-before-%Y%m%d-%H%M%S")
    originals = {}
    for path in changes:
        dest = backup / path.relative_to(MO / "mods")
        dest.parent.mkdir(exist_ok=True, parents=True)
        originals[path] = path.read_bytes()
        with dest.open("xb") as out:
            out.write(originals[path])
    print(backup)
    try:
        for path, new in changes.items():
            path.write_bytes(new)
        assert dict(targets()) == plan and all(
            k.read_bytes() == v for k, v in plan.items()
        )
    except BaseException:
        for path, old in originals.items():
            path.write_bytes(old)
        raise
    print("Verified")


if __name__ == "__main__":
    main()
