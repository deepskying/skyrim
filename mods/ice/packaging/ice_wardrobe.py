"""Pack ice-N presets into a standalone ESL-flagged add-on for BingShuang."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "serana-enhancement/source"))
from wardrobe import build, read, records, fields, u, z, PROFILE


class Frost:
    name = "BSHairWardrobe"
    root = ROOT
    scripts = ROOT / "packaging"
    slots = (
        52,
        60,
        62,
        67,
        95,
        117,
        150,
        192,
        198,
        209,
        226,
        231,
        242,
        243,
        247,
        257,
        264,
        275,
        282,
        284,
        300,
        342,
        348,
        367,
        369,
        388,
        398,
        460,
    )
    dint = {67: "Chain Reaction", 367: "Anchor"}
    ks = {150: "Moonrise"}
    yun = {369: "Angel", 398: "bella"}
    namespace = "bingshuang\\wardrobe\\"
    editor = "BSHair"
    preset = "ice"
    masters = ("Skyrim.esm", "Dawnguard.esm", "BingShuang.esp")
    primary = 0x02000871
    races = (0x13746,)


if __name__ == "__main__":
    assert (
        "*BingShuang.esp"
        in (PROFILE / "plugins.txt").read_text("utf-8-sig").splitlines()
    )
    data = {
        j & 0xFFFFFF: (t, dict(fields(b)))
        for t, j, _, b in records(read("BingShuang.esp"))
        if j >> 24 == 3
    }
    assert data[0x898][1]["EDID"] == z("BingShuangRef")
    assert data[0x871][1]["EDID"] == z("BingShuangCustomRace")
    assert data[0x904][0] == "ARMO" and u(data[0x904][1]["BOD2"]) == 2
    build(Frost)
