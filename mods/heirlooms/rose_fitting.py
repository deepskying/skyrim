"""Reversible dev fitting for SNHeirlooms 1.0.1 without changing MO2 plugin order."""

from pathlib import Path
from collections import defaultdict
from argparse import ArgumentParser
import sys

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / "serana-enhancement/source"))
from build import fields, group, p, record, records, sub, u

APP = "SeranaNocturne - Appearance.esp"
ACTOR = 0x02002B6C
OUTFIT = 0x04000824
SOURCE = ROOT / "build/SNHeirlooms-1.0.1"
BACKUP = ROOT / "build/rose-fitting-original"
PARTS = [0x800, 0x820, 0x821, 0x822, 0x823, 0x824]


def fitting(original):
    groups = defaultdict(list)
    base = list(records(original))
    assert [r[0] for r in base] == ["TES4", "ARMO", "NPC_"]
    header = base[0][3]
    assert [v.rstrip(b"\0") for k, v in fields(header) if k == "MAST"] == [
        b"Skyrim.esm",
        b"Update.esm",
        b"Dawnguard.esm",
        b"SeranaNocturne.esp",
    ]
    for kind, fid, flags, data in base[1:]:
        if fid == ACTOR:
            assert dict(fields(data))["DOFT"] == p(0x03000850)
            data = b"".join(
                sub(k, p(OUTFIT) if k == "DOFT" else v) for k, v in fields(data)
            )
        groups[kind].append(record(kind, fid, flags, data))
    # The source has CompanionCore.esm before SeranaNocturne.esp.
    mapping = {0x05000000 + i: 0x04000000 + i for i in PARTS}
    mapping.update({0x04000822: 0x03000822, 0x04000823: 0x03000823})
    for kind, fid, flags, data in records((SOURCE / "SNHeirlooms.esp").read_bytes()):
        if fid not in mapping or fid >> 24 != 5:
            continue
        body = bytearray()
        for k, v in fields(data):
            if k in ("KWDA", "INAM", "MODL", "RNAM"):
                ids = [u(v, i) for i in range(0, len(v), 4)]
                v = b"".join(p(mapping[x] if x >> 24 >= 3 else x) for x in ids)
            if k == "EDID" and kind != "KYWD":
                v = b"RoseFitting" + v
            body.extend(sub(k, v))
        groups[kind].append(record(kind, mapping[fid], flags, bytes(body)))
    count = sum(1 + len(g) for g in groups.values())
    assert count == 13 and header[:4] == b"HEDR"
    header = header[:10] + p(count) + header[14:]
    result = record("TES4", 0, base[0][2], header) + b"".join(
        group(k.encode(), 0, b"".join(groups[k]))
        for k in ["KYWD", "ARMO", "NPC_", "ARMA", "OTFT"]
    )
    check = {i: dict(fields(d)) for _, i, _, d in records(result)}
    assert check[ACTOR]["DOFT"] == p(OUTFIT)
    assert check[OUTFIT]["INAM"] == b"".join(
        map(p, [0x04000820, 0x04000821, 0x03000822, 0x03000823])
    )
    for n in range(2):
        armor = check[0x04000820 + n]
        assert armor["KWDA"].endswith(p(0x04000800))
        model = SOURCE / "meshes" / check[u(armor["MODL"])]["MOD3"][:-1].decode()
        assert model.is_file()
    return result


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--restore", action="store_true")
    args = parser.parse_args()
    target = args.folder / APP
    backup = BACKUP / APP
    original = backup.read_bytes() if backup.exists() else target.read_bytes()
    patched = fitting(original)
    files = [p for p in SOURCE.rglob("sr378*") if p.is_file()]
    assert len(files) == 4
    assert target.read_bytes() in (original, patched), (
        "Appearance changed since fitting"
    )
    for path in files:
        dest = args.folder / path.relative_to(SOURCE)
        assert not dest.exists() or dest.read_bytes() == path.read_bytes()
    if not backup.exists():
        BACKUP.mkdir(parents=True, exist_ok=True)
        backup.write_bytes(original)
    if not args.restore:
        for path in files:
            dest = args.folder / path.relative_to(SOURCE)
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(path.read_bytes())
    data = original if args.restore else patched
    tmp = target.with_suffix(".rose-tmp")
    tmp.write_bytes(data)
    try:
        tmp.replace(target)
    except PermissionError:
        # MO2 can hold the plugin open without allowing a rename.
        with target.open("r+b") as stream:
            previous = stream.read()
            assert previous in (original, patched)
            try:
                stream.seek(0)
                stream.write(data)
                stream.truncate()
                stream.flush()
            except OSError:
                stream.seek(0)
                stream.write(previous)
                stream.truncate()
                raise
        tmp.unlink()
    assert target.read_bytes() == data
    print("Restored" if args.restore else "Applied", target, "backup", backup)


if __name__ == "__main__":
    main()
