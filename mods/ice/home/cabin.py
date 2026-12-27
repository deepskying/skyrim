"""Interior kit and Tamriel entrance. Coordinates in game units. No vanilla LAND or NAVM edit."""

import math

import ward
from forms import fields, get, group, p, record, records, st, sub, z
from geometry import Mesh

H = 0x04000000
C = H + 0x804
X, Y, Z = 179584, -121984, 12160


def ed(name):
    return sub("EDID", z(name))


def full(name):
    return sub("FULL", z(name))


def pos(x, y, z0, yaw=0):
    return st.pack("<6f", x, y, z0, 0, 0, math.radians(yaw))


def nav():
    # Grid cells leave clearance along sleeping alcoves, kitchen and furniture.
    verts = {}
    tris = []

    def vertex(x, y):
        return verts.setdefault((x, y), len(verts))

    for x in range(-704, 704, 64):
        for y in range(-448, 448, 64):
            a, b = x + 32, y + 32
            if b == 96 and min(abs(a - i) for i in [-512, 0, 512]) > 38:
                continue
            if b > 96 and abs(abs(a) - 256) < 40:
                continue
            if b > 255 and min(abs(a - i) for i in [-512, 0, 512]) < 144:
                continue
            if b > 383 and abs(a) > 65:
                continue
            if abs(a + 286) < 178 and abs(b + 174) < 157:
                continue
            if abs(a - 418) < 132 and b < -319:
                continue
            if a > 565 and b < 5:
                continue
            if abs(a + 560) < 122 and b < -364:
                continue
            q = [
                vertex(x, y),
                vertex(x + 64, y),
                vertex(x + 64, y + 64),
                vertex(x, y + 64),
            ]
            tris += [(q[0], q[1], q[2]), (q[2], q[3], q[0])]
    edges = {(a, b): i for i, t in enumerate(tris) for a, b in zip(t, t[1:] + t[:1])}
    graph = {
        i: [edges.get((b, a), -1) for a, b in zip(t, t[1:] + t[:1])]
        for i, t in enumerate(tris)
    }
    seen = set()
    todo = [0]
    while todo:
        j = todo.pop()
        if j != -1 and j not in seen:
            seen.add(j)
            todo.extend(graph[j])
    assert len(seen) == len(tris), (len(seen), len(tris))
    parent = p(0xA5E9A03C) + p(0) + p(C)
    v = (
        p(12)
        + parent
        + p(len(verts))
        + b"".join(st.pack("<3f", x, y, 1) for x, y in verts)
    )
    v += p(len(tris)) + b"".join(
        st.pack("<6hHH", *t, *graph[i], 0x800, 0) for i, t in enumerate(tris)
    )
    v += (
        bytes(12)
        + p(1)
        + st.pack("<8f", 1408, 896, -704, -448, 0, 704, 448, 2)
        + p(len(tris))
        + st.pack(f"<{len(tris)}H", *range(len(tris)))
    )
    info = p(H + 0x807) + p(0) + st.pack("<3f", 0, -160, 1) + bytes(17) + parent
    return record("NAVM", H + 0x807, 0, sub("NVNM", v)), record(
        "NAVI",
        H + 0x809,
        0,
        sub("NVER", p(12)) + sub("NVMI", info) + sub("NVPP", bytes(8)),
    )


def create(groups):
    def static(i, name, bounds):
        groups["STAT"].append(
            record(
                "STAT",
                H + i,
                0,
                ed("BSH" + name)
                + sub("OBND", st.pack("<6h", *bounds))
                + sub("MODL", z("BSHome\\" + name + ".nif"))
                + sub("DNAM", bytes(8)),
            )
        )

    for i, (name, _, bounds) in enumerate(ward.models(Mesh), 0xA01):
        static(i, name, bounds)
    static(0x80A, "Cottage", (-610, -550, -120, 610, 470, 648))
    static(0x80B, "Timber", (-780, -515, 0, 780, 515, 276))
    static(0x82D, "Quilt", (-50, -70, 0, 50, 60, 30))
    static(0x82E, "Notes", (-29, -20, -1, 29, 20, 2))
    static(0x82F, "Seats", (-27, -17, -1, 25, -5, 1))
    static(0x80C, "Resonance", (-9, -9, -16, 9, 9, 16))
    groups["MISC"].append(
        record(
            "MISC",
            H + 0x808,
            0,
            ed("BSHCrystal")
            + sub("OBND", st.pack("<6h", -9, -9, -16, 9, 9, 16))
            + full("共鸣冰晶")
            + sub("MODL", z("BSHome\\Resonance.nif"))
            + sub("DATA", bytes(8)),
        )
    )
    # Link only physical traits from a base game elderly woman. New AI, outfit and identity.
    npc = ed("BSHMother") + sub("OBND", st.pack("<6h", -22, -14, 0, 22, 14, 128))
    npc += (
        sub("ACBS", st.pack("<I5Hh4H", 0x33, 0, 0, 32, 0, 0, 100, 35, 1, 0, 0))
        + sub("VTCK", p(0x13AE1))
        + sub("TPLT", p(0x13BB6))
        + sub("RNAM", p(0x67CD8))
    )
    npc += sub("AIDT", bytes([0, 1, 50, 3, 4, 1]) + bytes(14)) + sub("PKID", p(0x9361E))
    npc += (
        sub("CNAM", p(0x1326B))
        + full("冰霜的母亲")
        + sub("DATA", b"")
        + sub(
            "DNAM",
            bytes([20] * 18) + bytes(18) + st.pack("<4H", 150, 360, 110, 0) + bytes(8),
        )
    )
    npc += (
        sub("NAM5", b"d")
        + sub("NAM6", st.pack("<f", 0.98))
        + sub("NAM7", st.pack("<f", 40))
        + sub("NAM8", p(1))
        + sub("DOFT", p(0x1DC10))
    )
    groups["NPC_"].append(record("NPC_", H + 0x805, 0, npc))
    ins = []
    ext = []
    temp = []
    serial = 0x840

    def obj(
        base,
        x,
        y,
        z0=0,
        yaw=0,
        key=None,
        extra=b"",
        outside=False,
        disabled=False,
        scale=1,
    ):
        nonlocal serial
        if key is None:
            key = serial
            serial += 1
        assert serial < 0x1000
        fixed = key < 0x840 or key >= 0xA00 or outside
        arr = ext if outside else ins if fixed else temp
        payload = sub("NAME", p(base)) + extra
        if key == 0x822:
            script = b"BSHSignal"
            payload = (
                sub("VMAD", st.pack("<4H", 5, 2, 1, len(script)) + script + bytes(3))
                + payload
            )
        if scale != 1:
            payload += sub("XSCL", st.pack("<f", scale))
        if outside:
            x, y, z0 = X + x, Y + y, Z + z0
        payload += sub("DATA", pos(x, y, z0, yaw))
        arr.append(
            record(
                "ACHR" if base == H + 0x805 else "REFR",
                H + key,
                (1024 if fixed else 0) | (2048 if disabled else 0),
                payload,
            )
        )

    def outside(*args, **kw):
        obj(*args, **kw, outside=True)

    def teleport(key, *args):
        return sub("XTEL", p(H + key) + pos(*args) + p(0))

    outside(H + 0x80A, 0, 0)
    # Inset wall kit supplies collision behind the board siding.
    for s in (-1, 1):
        for x in (-384, -128, 128, 384):
            outside(0xCB90A, x, 366 * s, -5)
        for y in (-256, 0, 256):
            outside(0xCB90A, 496 * s, y, -5, 90)
    outside(0x12EB1, 0, -409, 0, 0, 0x80D, teleport(0x80E, 0, -346, 8, 0))
    obj(0x12EB1, 0, -490, 0, 180, 0x80E, teleport(0x80D, X, Y - 570, Z + 18, 180))
    outside(0x185B2, -345, -459, 6)
    outside(0x2D847, 78, -452, 132)
    outside(0x94E66, 88, -485, 140)
    # Keep existing furniture IDs stable. Persistent markers also work in visited cells.
    obj(0x3B, 512, 333, 36, key=0x830)
    obj(0x3B, -512, 333, 36, key=0x831)
    outside(0x3B, 0, -970, 18, 180, 0x832)
    outside(0x3B, 211, -535, 16, 180, 0x819)
    outside(0x3B, -118, -580, 18, 180, 0x81A)
    outside(0x3B, 158, -638, 20, 180, 0x81B)
    outside(
        0x10,
        0,
        -660,
        24,
        180,
        0x825,
        sub("XMRK", b"")
        + sub("FNAM", b"\0")
        + full("冰霜的山中小屋")
        + sub("TNAM", st.pack("<H", 14)),
    )
    obj(H + 0x80B, 0, 0)
    for x in range(-640, 641, 256):
        for y in (-384, -128, 128, 384):
            obj(0x985A2, x, y)
        obj(0xCB90A, x, -512, 0, 180)
        obj(0xCB90A, x, 512)
    for x in (-768, 768):
        for y in (-384, -128, 128, 384):
            obj(0xCB90A, x, y, 0, 90 if x < 0 else 270)
    for s in (-1, 1):
        for y in (201, 406):
            obj(0xCB90A, s * 256, y, 0, 90, scale=0.85)
    for x in (-512, 0, 512):
        for s in (-1, 1):
            obj(0xCB90A, x + s * 164, 96, scale=0.72)
            obj(0xCB90A, x + s * 164, 96, 90, scale=0.72)
        obj(0x6B36B if not x else 0x3B6E8, x, 333, 0, 0)
        obj(0x94E66, x, 288, 163)
        obj(0x2F239, x + 181, 315)
        obj(0x2D847, x + 181, 315, 64)
    obj(0x24CB9, -286, -180)
    obj(0xDEE11, -286, -180, 1, 90)
    obj(0x2EC1C, -290, -292, 0, 180)
    obj(0x2EC1C, -290, -73)
    obj(0x2EC1C, -666, -312, 0, 270, 0x820)
    obj(0x2BCD5, -439, -180, 0, 0, 0x823, disabled=True)
    obj(0x2D847, -290, -180, 192, 0, 0x821)
    obj(0x3B, -332, -180, 110, 0, 0x828)
    for x, y in [(-286, -212), (-286, -148), (-205, -180), (-367, -180)]:
        obj(0xE2617, x, y, 65)
        obj(0x319E3, x + 17, y + 13, 66)
    obj(0x10DE3D, 165, 311, 65)
    obj(0x10DE3D, 150, 325, 65, scale=0.8)
    obj(0x24CB9, 419, -424)
    obj(H + 0x82E, 425, -415, 64, 180, 0x829, disabled=True)
    obj(H + 0x82F, 425, -415, 65.6, 180, 0x82A, disabled=True)
    obj(0x4C3C6, 381, -416, 64)
    obj(0x4C3C8, 381, -416, 83)
    obj(0x86017, 481, -433, 64)
    obj(0xE0E95, 562, -144, 0, 90)
    obj(0x35F4A, 650, -144, 14, 0, scale=0.67)
    obj(0x9CB00, 565, -144, 90)
    obj(0x185B6, 696, 21)
    obj(0x36ED3, 378, -141, 3, 0, 0x824, disabled=True)
    obj(0x185B6, 610, -247, 5, 0, 0x826, disabled=True)
    obj(H + 0x82D, 378, -150, 10, 0, 0x827, disabled=True)
    obj(0x2E6CD, -704, -99, 0, 270)
    obj(0x94E66, -304, -198, 153)
    obj(0x94E66, 130, -306, 152)
    obj(0x2F239, -624, -380)
    obj(0x2D847, -624, -380, 65)
    obj(H + 0x805, -500, -65, 6, 110, 0x806)
    obj(H + 0x80C, 359, -408, 65, 0, 0x822, disabled=True)
    for key, (x, y, h, yaw) in enumerate(
        [
            (-73, -94, 220, 0),
            (-523, -145, 91, 0),
            (-133, -180, 90, 0),
            (-290, -180, 0, 110),
            (-360, 212, 260, 0),
            (-593, 202, 95, 0),
            (126, 195, 195, 0),
            (265, -160, 261, 0),
            (383, 188, 83, 0),
        ],
        0x810,
    ):
        obj(0x3B, x, y, h, yaw, key)
    ward.place(obj, outside, H)
    mesh, navinfo = nav()
    groups["NAVI"].append(navinfo)
    lighting = bytearray(92)
    st.pack_into("<3I", lighting, 0, 0x374353, 0x395986, 0x352520)
    st.pack_into("<f", lighting, 36, 1)
    st.pack_into("<I", lighting, 88, 0x9F)
    room = record(
        "CELL",
        C,
        0,
        ed("BSHMountainHome")
        + full("冰霜的山中小屋")
        + sub("DATA", b"\x21\0")
        + sub("XCLL", lighting)
        + sub("LTMP", p(0xA1196)),
    )
    inner = group(
        p(C), 6, group(p(C), 8, b"".join(ins)) + group(p(C), 9, mesh + b"".join(temp))
    )
    groups["CELL"].append(
        group(p(0x804 % 10), 2, group(p(0x804 // 10 % 10), 3, room + inner))
    )
    # Preserve world metadata, never export landscape, distant-reference grids or offsets.
    world = next(a for k, j, f, a in records(get("WRLD")) if j == 60)
    meta = b"".join(
        sub(k, z("天际") if k == "FULL" else v)
        for k, v in fields(world)
        if k not in ("RNAM", "OFST")
    )
    wc = record(
        "CELL",
        0xD74,
        1024,
        sub("DATA", b"\2\0")
        + sub("XCLC", st.pack("<III", 0, 0, 0x1700))
        + sub("LTMP", p(0))
        + sub("XCLW", p(0xCF000000)),
    )
    groups["WRLD"].append(
        record("WRLD", 60, 0, meta)
        + group(p(60), 1, wc + group(p(0xD74), 6, group(p(0xD74), 8, b"".join(ext))))
    )


if __name__ == "__main__":
    from collections import defaultdict

    g = defaultdict(list)
    create(g)
    print(list(g))
