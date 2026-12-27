import struct as st
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "source"))
from build import fields, group, p, record, records, sub, u, z

__all__ = [
    "GAME",
    "fields",
    "get",
    "group",
    "p",
    "record",
    "records",
    "st",
    "sub",
    "u",
    "z",
]

GAME = Path.home() / "Desktop/games/+skyrim"
DATA = GAME / "SkyrimSE/Data"


def tops(name="Skyrim.esm"):
    with (DATA / name).open("rb") as f:
        f.seek(24 + u(f.read(24), 4))
        while h := f.read(24):
            yield h[8:12].decode(), f.tell(), u(h, 4) - 24
            f.seek(u(h, 4) - 24, 1)


def get(k, name="Skyrim.esm"):
    _, i, n = next(t for t in tops(name) if t[0] == k)
    with (DATA / name).open("rb") as f:
        f.seek(i)
        return f.read(n)
