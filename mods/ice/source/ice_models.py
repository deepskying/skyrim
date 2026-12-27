"""Original rigid SE effects. Model coordinates are in game units, with the tip along +Z."""

import math
import crystal_wings
import random
import struct
from functools import lru_cache
from pathlib import Path

NAMES = (
    "Crystal",
    "Outer",
    "Inner",
    "Flurry",
    "Wave",
    "Burst",
    "Trail",
    "Cage",
    "Lance",
    "Ridge",
    "Hail",
    "RedCrystal", "RedMist", "RedBurst", "RedRidge", "RedHail", "RedTrail",
    "BloodWing", "Bat", "Orb", "Thread", "BloodWingR", "WingShard",
)


def pack(fmt, *values):
    return struct.pack("<" + fmt, *values)


def sized(s):
    return pack("I", len(s)) + s


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def mul(v, k):
    return tuple(x * k for x in v)


def sub(a, b):
    return add(a, mul(b, -1))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y * w - z * v, z * u - x * w, x * v - y * u


def norm(a):
    return mul(a, 1 / math.hypot(*a))


def polar(angle, r, z=0):
    return math.cos(angle) * r, math.sin(angle) * r, z


# Keep the old palettes for the bat swarm, moon and thin magical filaments.
MINERALS = {"Crystal", "Inner", "Wave", "Burst", "Trail", "Cage", "Lance", "Ridge", "Hail"}


def geometry(name):
    faces = []
    mineral = name in MINERALS
    body, rim = [], []
    ordinal = 0

    def spike(a, b, r, sides=4, waist=0.45):
        nonlocal ordinal
        ordinal += 1
        axis = norm(sub(b, a))
        x = norm(cross(axis, (0, 0, 1) if abs(axis[2]) < 0.9 else (0, 1, 0)))
        y = cross(axis, x)
        mid = add(a, mul(sub(b, a), waist))
        ring = [
            add(
                mid,
                add(
                    mul(x, r * math.cos(i * math.tau / sides)),
                    mul(y, r * math.sin(i * math.tau / sides)),
                ),
            )
            for i in range(sides)
        ]
        for i, pt in enumerate(ring):
            if mineral:
                # Unwrap each closed spindle along its axis. The shared equator uses
                # exactly the same UVs on both cones. Clip narrow strips for lit edges.
                end = ring[(i + 1) % sides]
                origin = (.18 + .31 * ordinal + i / sides) % 1
                v = (.07 + .13 * ordinal) % .24
                span = 1 / sides
                bottom = (a, (origin + span / 2, v))
                top = (b, (origin + span / 2, v + .74))
                def seam(t):
                    return add(pt, mul(sub(end, pt), t)), (origin + span*t, v + waist*.74)
                cuts = (0, .035, .965, 1) if name in ("Lance", "Ridge", "Crystal") and r >= 4 else (0, 1)
                for lo, hi in zip(cuts, cuts[1:]):
                    left, right = seam(lo), seam(hi)
                    target = rim if hi - lo < .1 else body
                    target.extend(((left, right, top), (right, left, bottom)))
                continue
            faces.extend(
                [(pt, ring[(i + 1) % sides], b), (ring[(i + 1) % sides], pt, a)]
            )

    def arc(r, width, count, z):
        for i in range(count):
            a = math.tau * i / count
            b = a + math.tau / count
            q = [
                polar(a, r - width, z),
                polar(a, r + width, z),
                polar(b, r + width, z),
                polar(b, r - width, z),
            ]
            if mineral:
                u, w = i * 4/count, (i+1) * 4/count
                a0, a1, b1, b0 = zip(q, ((u,.32), (u,.42), (w,.42), (w,.32)))
                body.extend(((a0,a1,b1), (a0,b1,b0)))
            else:
                faces.extend([(q[0], q[1], q[2]), (q[0], q[2], q[3])])

    rng = random.Random(name)
    if name == "Bat":
        # Fan-shaped membranes with a scalloped trailing edge and raised ribs.
        scale = 0.115
        for side in (-1, 1):
            def point(x, y, z):
                return mul((side*x, y, z), scale)
            base, joint = point(0, 0, 0), point(64, 62, -21)
            spike(base, joint, 5 * scale)
            spike(joint, point(72, 82, -18), 3 * scale)
            prev = base
            for i, (x, y) in enumerate(((25,-48),(66,-34),(107,-10),(143,26),(163,66))):
                tip = point(x, y, -28 + 5*i)
                spike(joint, tip, scale * (4 if i==4 else 2))
                mid = add(mul(add(prev,tip), .39), mul(joint,.22))
                for a, b in ((prev, mid), (mid, tip)):
                    faces.extend([(joint,a,b),(joint,b,a)])
                prev = tip
    elif name == "Orb":
        for i in range(72):
            a = math.tau*i/72
            b = math.tau*(i+1)/72
            faces.extend([((0,0,1),polar(a,64),polar(b,64)),((0,0,-1),polar(b,64),polar(a,64))])
        arc(69,1,96,0)
        arc(75,.35,96,0)
    elif name == "WingShard":
        spike((0, 0, -4), (0, 0, 4), 1.65, 5, 0.5)
    elif name == "Thread":
        spike((0,0,-.5),(0,0,.5),.029,5)
    elif name == "Crystal":
        spike((0, 0, -22), (0, 0, 36), 6, 6, 0.32)
        for i in range(6):
            a = math.tau * i / 6
            spike(polar(a, 2, -12), polar(a, 9, -24 + i % 2 * 5), 2, 4)
            spike(polar(a, 6, -6), polar(a, 1, 25), 0.65, 3)
    elif name == "Inner":
        r = 82
        arc(r, 0.22, 144, 0)
        arc(r - 3, 0.1, 144, 0)
        for i in range(48):
            a = math.tau * i / 48
            spike(polar(a, r - 2), polar(a, r - (10 if i % 4 == 0 else 5)), 0.53, 4)
            if i % 4 == 0:
                for sign in (-1, 1):
                    spike(polar(a, r - 10), polar(a + sign * 0.052, r - 5), 0.22, 3)
        for i in range(6):
            a = i * math.pi / 3
            spike(polar(a, 72), polar(a + 2 * math.pi / 3, 72), 0.22, 4)
    elif name == "Wave":
        arc(98, 0.6, 128, 1)
        for i in range(54):
            a = math.tau * i / 54
            spike(
                polar(a, 92, -2),
                polar(a, 100, rng.uniform(4, 18)),
                rng.uniform(0.4, 1.3),
                5,
            )
    elif name == "Lance":
        spike((0, 0, -54), (0, 0, 88), 12, 6, 0.27)
        for i in range(6):
            a = i * math.tau / 6
            spike(polar(a, 4, -6), polar(a, 20, -54), 4, 5)
            spike(polar(a, 12, -18), polar(a, 1, 79), 1.6, 3)
    elif name == "Ridge":
        spike((0, 0, -12), (0, 0, 138), 29, 6, 0.22)
        for i in range(7):
            a = i * math.tau / 7
            spike(polar(a, 14, -8), polar(a, 42, rng.uniform(35, 90)), 13, 5, 0.23)
    elif name == "Hail":
        for i in range(9):
            a = i * 2.4
            r = 31 * math.sqrt(i)
            spike(polar(a, r, 8), polar(a, r, -rng.uniform(6, 18)), 2, 5, 0.3)
    elif name == "Burst":
        for _ in range(20):
            a = rng.uniform(0, math.tau)
            spike(polar(a, 5), polar(a, rng.uniform(16, 36), rng.uniform(-28, 28)), 1.6)
    elif name == "Trail":
        for i in range(5):
            a = i * math.tau / 5
            spike(polar(a, 1, -90 + i * 8), polar(a, 3, 5), 1.25, 3, 0.8)
    elif name == "Cage":
        for i in range(12):
            a = i * math.tau / 12
            spike(polar(a, 36, -6), polar(a, 25, rng.uniform(65, 130)), 9, 5, 0.28)
    if mineral:
        assert body and not faces
        return [body, rim] if rim else [body]
    return faces


def fog_band(rising):
    # UVs wrap an integer number of times. Both edges of the texture fade to zero.
    faces, uvs = [], []
    segments = 144

    def vertex(i, v):
        a = math.tau * i / segments
        swell = math.sin(7 * a) + 0.55 * math.cos(11 * a) + 0.32 * math.sin(17 * a)
        if rising:
            r = 96.5 + 1.65 * swell + 5 * v
            z = -2 + v * (8 + 2.4 * swell) + 0.7 * math.sin(5 * a)
        else:
            r = 78 + 2 * swell + 33 * v
            z = 0.6 + 0.45 * math.sin(6 * a) + v * (1.4 + 0.5 * math.cos(13 * a))
        return polar(a, r, z), (i / segments * (7 if rising else 4), v)

    for i in range(segments):
        a, b, c, d = vertex(i, 0), vertex(i + 1, 0), vertex(i + 1, 1), vertex(i, 1)
        for tri in ((a, d, c), (a, c, b)):
            faces.append([pt for pt, _ in tri])
            uvs.extend(uv for _, uv in tri)
    return faces, uvs


@lru_cache(maxsize=1)
def mist_texture():
    # Periodic value noise, distorted by two slower fields for wispy curls.
    rng = random.Random("BingShuang-Mist")
    width, height = 512, 128

    def field(nx, ny):
        grid = [[rng.random() for _ in range(nx)] for _ in range(ny)]

        def sample(u, v):
            x, y = (u % 1) * nx, (v % 1) * ny
            i, j = int(x), int(y)
            a, b = x - i, y - j
            a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
            p, q = grid[j % ny], grid[(j + 1) % ny]
            return ((1 - a) * p[i % nx] + a * p[(i + 1) % nx]) * (1 - b) + (
                (1 - a) * q[i % nx] + a * q[(i + 1) % nx]
            ) * b

        return sample

    warp = field(6, 3)
    noise = [field(6 << i, 3 << i) for i in range(5)]
    pixels = bytearray()
    for y in range(height):
        v = y / (height - 1)
        for x in range(width):
            u = x / width
            bend = warp(u, v) - 0.5
            p = u + 0.055 * math.sin(math.tau * (v + 2 * bend))
            q = v + 0.42 * bend + 0.06 * math.sin(math.tau * 5 * u)
            density = sum(
                layer(p, q) * weight
                for layer, weight in zip(noise, (0.43, 0.27, 0.16, 0.09, 0.05))
            )
            cloud = min(1, max(0, (density - 0.25) * 2.25))
            edge = math.sin(math.pi * v) ** 1.8
            alpha = round(158 * edge * cloud**1.35)
            pixels.extend(
                (255, round(186 + 52 * cloud), round(121 + 80 * cloud), alpha)
            )
    header = bytearray(palette([(0, 0, 0)] * 4)[:128])
    struct.pack_into("<III", header, 12, height, width, width * 4)
    return bytes(header + pixels)


def model(name):
    wing = name in ("BloodWing", "BloodWingR")
    red = name.startswith("Red") or name in ("Bat", "Orb", "Thread", "WingShard")
    fog = name in ("Outer", "Flurry", "RedMist")
    base_name = name.removeprefix("Red")
    mineral = base_name in MINERALS
    transparent = fog or name == "Cage"
    gradient = name == "Ridge"
    def node(index, flags):
        return pack(
            "IIiI13fi", index, 0, -1, flags, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, -1
        )

    if wing or mineral:
        surfaces = crystal_wings.meshes(1 if name == "BloodWing" else -1) if wing else geometry(base_name)
        parts = [([tuple(v[0] for v in tri) for tri in mesh], [v[1] for tri in mesh for v in tri])
                 for mesh in surfaces]
    else:
        parts = [fog_band(name == "Flurry") if fog else (geometry(name.removeprefix("Red")), None)]
    root = node(0, 0x8000E) + pack("I", len(parts)) + b"".join(pack("I", 1+3*i) for i in range(len(parts))) + pack("I",0)
    blocks = [root]
    types = [b"NiNode"]
    strings = [b"Scene Root"]
    for part, (faces, uvs) in enumerate(parts):
        strings.append(("BingShuang" + name + ("Edge" if part else "")).encode())
        shape_id = len(blocks)
        chunks = []
        for i, (a, b, c) in enumerate(faces):
            normal = norm(cross(sub(b, a), sub(c, a)))
            tangent = norm(sub(b, a))
            if wing or mineral:
                ua, ub, uc = uvs[3*i:3*i+3]
                du, dv = sub(ub,ua)
                eu, ev = sub(uc,ua)
                det = du*ev - dv*eu
                assert abs(det)>1e-10
                tangent = norm(mul(sub(mul(sub(b,a),ev),mul(sub(c,a),dv)),1/det))
            bitangent = cross(normal, tangent)
            if (wing or mineral) and det < 0:
                bitangent = mul(bitangent,-1)
            for j, pos in enumerate([a, b, c]):
                vec = (*normal, bitangent[1], *tangent, bitangent[2])
                chunks.append(
                    pack(
                        "4f2e8B",
                        *pos,
                        bitangent[0],
                        *(
                            uvs[i * 3 + j]
                            if uvs is not None
                            else ((0.125, 0.375, 0.625, 0.875)[i % 4], (0.25, 0.75, 0.5)[j])
                        ),
                        *(round((v + 1) * 127.5) for v in vec),
                    )
                )
                if gradient:
                    # Vertex tint keeps the B7 maps intact and darkens the buried base.
                    t = min(1, max(0, pos[2] / 90))
                    chunks[-1] += pack("4B", round(70+185*t), round(66+189*t), round(158+97*t), 255)
        n = len(chunks)
        assert 0 < n < 65536
        data = b"".join(chunks) + pack(f"{n}H", *range(n))
        radius = max(math.hypot(*v) for face in faces for v in face) + 1
        shape = (
            node(part+1, 0)
            + pack("4fiii", 0, 0, 0, radius, -1, shape_id+1, 4 if transparent else -1)
            + bytes.fromhex("0804650700b00300" if gradient else "0704650000b00100")
            + pack("HHI", len(faces), n, len(data))
            + data
        )
        shape += pack("I", 0)  # SSE trailing particle data length
        paths = [
            b"textures\\BingShuang\\Magic\\Ice" + s + b".dds" for s in (b"", b"_n", b"_g")
        ]
        if wing or mineral:
            rose = red or wing
            edge = (1,.015,.025,1.2) if rose else (.16,.95,1,1.45)
            power, specular = (.45,.42) if rose else (.55,.60)
            flags = 0x50 if transparent else 0x41
            if gradient:
                flags |= 0x20
            shader = pack(
                "IiIiII4fI4fI9f", 2,-1,0,-1,0x80400000 if part else 0x80400001,
                flags,0,0,1,1,shape_id+2, *(edge if part else (1,1,1,power)),
                3,.68 if transparent else 1,0,1 if part else 85,1,1,1,1 if part else specular,.3,2,
            )
            if rose:
                base = b"RoseEdge" if part else b"RoseJade"
                paths = [p.replace(b"Ice", base) for p in paths]
                paths[0] = paths[0].replace(b".dds", b"_d.dds")
            elif part:
                # B7 uses a cyan diffuse strip and the same neutral normal/glow as R5.
                paths = [paths[0].replace(b"Ice", b"OceanEdge_d"),
                         *(p.replace(b"Ice", b"RoseEdge") for p in paths[1:])]
        else:
            tint = (1, .012, .032) if red else (.08, .53, 1)
            shader = pack(
                "IiIiII4fI4fI9f", 2, -1, 0, -1, 0x80400000, 0x50 if fog else 0x41,
                0, 0, 1, 1, shape_id+2, *tint, .55 if fog else 1.25,
                3, 1, 0, 1, 1, 1, 1, 1, .3, 2,
            )
            base = (b"BloodMist" if red else b"Mist") if fog else b"Blood"
            paths = [p.replace(b"Ice", base) for p in paths]
        textures = pack("I", 9) + b"".join(sized(s) for s in paths + [b""] * 6)
        blocks.extend((shape,shader,textures))
        types.extend((b"BSTriShape",b"BSLightingShaderProperty",b"BSShaderTextureSet"))
    if transparent:
        assert len(parts) == 1
        blocks.append(pack("iIiHB", -1, 0, -1, 0x00ED, 0))
        types.append(b"NiAlphaProperty")
    count = len(blocks)
    unique_types = list(dict.fromkeys(types))
    header = (
        b"Gamebryo File Format, Version 20.2.0.7\n"
        + pack("IBIII", 0x14020007, 1, 12, count, 100)
        + b"\1\0" * 3
    )
    header += (
        pack("H", len(unique_types))
        + b"".join(sized(s) for s in unique_types)
        + pack(f"{count}H{count}I", *(unique_types.index(t) for t in types), *map(len, blocks))
    )
    return (
        header
        + pack("II", len(strings), max(map(len, strings)))
        + b"".join(sized(s) for s in strings)
        + pack("I", 0)
        + b"".join(blocks)
        + pack("II", 1, 0)
    )


def palette(colors):
    # A tiny 4-band BGRA8 material lookup. No external texture dependencies.
    header = pack(
        "31I",
        124,
        0x100F,
        16,
        16,
        64,
        0,
        0,
        *([0] * 11),
        32,
        65,
        0,
        32,
        0xFF0000,
        0xFF00,
        0xFF,
        0xFF000000,
        0x1000,
        0,
        0,
        0,
        0,
    )
    return (
        b"DDS "
        + header
        + b"".join(bytes((b, g, r, 255)) * 4 for r, g, b in colors) * 16
    )


def mineral_textures():
    folder = Path(__file__).resolve().parents[2] / "arcane-arsenal/data/textures/weapons/arcanearsenal"
    magic = Path("textures/BingShuang/Magic")
    for source, dest in (("aa_luminous_pinkjade", "RoseJade"), ("aa_red", "RoseEdge"),
                         ("aa_layered_ocean", "Ice"), ("aa_ariesblue", "OceanEdge")):
        for suffix in ("_d", "_n", "_g"):
            if dest == "OceanEdge" and suffix != "_d":
                continue
            blob = (folder / f"{source}{suffix}.dds").read_bytes()
            assert blob.startswith(b"DDS ")
            key = "" if dest == "Ice" and suffix == "_d" else suffix
            yield magic / f"{dest}{key}.dds", blob


def resources():
    yield from mineral_textures()
    for name in NAMES:
        yield Path("meshes/BingShuang/Magic") / (name + ".nif"), model(name)
    folder = Path("textures/BingShuang/Magic")
    mist = mist_texture()
    yield folder / "Mist.dds", mist
    red = bytearray(mist)
    for i in range(128, len(red), 4):
        red[i:i+3] = bytes((21, 4, 204))
    yield folder / "BloodMist.dds", bytes(red)
    yield folder / "Blood.dds", palette([(62, 1, 13), (203, 8, 35), (125, 2, 18), (255, 60, 72)])
    for prefix in ("Blood", "BloodMist"):
        yield folder / (prefix + "_n.dds"), palette([(128, 128, 255)] * 4)
        yield folder / (prefix + "_g.dds"), palette([(v, v, v) for v in (22, 98, 41, 160)])
    yield folder / "Mist_n.dds", palette([(128, 128, 255)] * 4)
    yield folder / "Mist_g.dds", palette([(145, 185, 218)] * 4)
