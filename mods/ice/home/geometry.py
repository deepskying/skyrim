"""Original SSE timber frame, eaves, lit windows, casework and pendant crystal."""

import math
import random
import struct
from collections import defaultdict

import ward


def pack(fmt, *v):
    return struct.pack("<" + fmt, *v)


def sized(s):
    return pack("I", len(s)) + s


def minus(a, b):
    return tuple(x - y for x, y in zip(a, b))


def cross(a, b):
    return tuple(a[i - 2] * b[i - 1] - a[i - 1] * b[i - 2] for i in range(3))


def unit(v):
    return tuple(q / math.hypot(*v) for q in v)


palette = {
    "snow": (203, 216, 227),
    "rose": (255, 93, 117),
    "oak": (108, 66, 39),
    "beam": (63, 37, 25),
    "brass": (182, 128, 57),
    "slate": (54, 68, 76),
    "shale": (65, 77, 81),
    "tile": (48, 61, 67),
    "rock": (118, 110, 98),
    "pane": (255, 172, 72),
    "frost": (74, 195, 238),
    "rim": (166, 246, 252),
    "wine": (128, 40, 28),
    "pine": (36, 83, 74),
    "paper": (192, 148, 95),
}
glow = {"rose": 1.25, "pane": 1.45, "frost": 0.82, "rim": 2.1}


class Mesh:
    def __init__(self):
        self.parts = defaultdict(list)

    def quad(self, m, a, b, c, d):
        self.parts[m].extend([(a, b, c), (c, d, a)])

    def box(self, m, x, y, z, w, d, h, angle=0, roll=0):
        a, b = math.cos(angle), math.sin(angle)
        c, s = math.cos(roll), math.sin(roll)
        pts = []
        for i in range(8):
            u, v, t = [
                size * (0.5 if i & (1 << k) else -0.5)
                for k, size in enumerate((w, d, h))
            ]
            r = c * u - s * t
            pts.append(
                (
                    x + r,
                    y + a * v - b * (s * u + c * t),
                    z + b * v + a * (s * u + c * t),
                )
            )
        for face in [
            (0, 2, 3, 1),
            (4, 5, 7, 6),
            (0, 1, 5, 4),
            (2, 6, 7, 3),
            (0, 4, 6, 2),
            (1, 3, 7, 5),
        ]:
            self.quad(m, *(pts[i] for i in face))

    def nif(
        self, *, label=b"BSHome", materials=None, normal_map=b"wood_n",
        transparent=False, fade_root=False,
    ):
        emission = glow if materials is None else materials
        if transparent:
            assert len(self.parts) == 1
        def node(idx, flags=0):
            return pack(
                "IIiI13fi", idx, 0, -1, flags, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, -1
            )

        names = [label] + [m.encode() for m in self.parts]
        blocks = [
            node(0, 0x8000E)
            + pack("I", len(self.parts))
            + b"".join(pack("I", 1 + i * 3) for i in range(len(self.parts)))
            + pack("I", 0)
        ]
        types = [b"BSFadeNode" if fade_root else b"NiNode"]
        for i, (mat, faces) in enumerate(self.parts.items(), 1):
            verts = bytearray()
            for a, b, c in faces:
                tangent = unit(minus(b, a))
                normal = unit(cross(tangent, minus(c, a)))
                bit = cross(normal, tangent)
                for point in (a, b, c):
                    uv = [
                        sum(x * y for x, y in zip(point, axis)) / 128
                        for axis in (tangent, bit)
                    ]
                    verts += pack(
                        "4f2e8B",
                        *point,
                        bit[0],
                        *uv,
                        *(
                            round(127.5 * (v + 1))
                            for v in (*normal, bit[1], *tangent, bit[2])
                        ),
                    )
            n = len(faces) * 3
            assert n < 65535
            verts += pack(f"{n}H", *range(n))
            rad = max(math.hypot(*v) for f in faces for v in f) + 1
            idx = len(blocks)
            shape = (
                node(i)
                + pack("4fiii", 0, 0, 0, rad, -1, idx + 1, 4 if transparent else -1)
                + bytes.fromhex("0704650000b00100")
                + pack("HHI", len(faces), n, len(verts))
                + verts
                + pack("I", 0)
            )
            lit = mat in emission
            shader = pack(
                "IiIiII4fI4fI9f",
                2 if lit else 0,
                -1,
                0,
                -1,
                0x80400000 if lit else 0x80000001,
                0x50 if transparent else 0x41 if lit else 1,
                0,
                0,
                1,
                1,
                idx + 2,
                1,
                1,
                1,
                emission.get(mat, 0),
                3,
                .48 if transparent else 1,
                0,
                23,
                1,
                1,
                1,
                0.15,
                0.3,
                2,
            )
            path = b"textures\\" + label + b"\\"
            tex = pack("I", 9) + b"".join(
                sized(s)
                for s in [
                    path + mat.encode() + b".dds",
                    path + normal_map + b".dds",
                    path + mat.encode() + b".dds" if lit else b"",
                ]
                + [b""] * 6
            )
            blocks.extend([shape, shader, tex])
            types.extend(
                [b"BSTriShape", b"BSLightingShaderProperty", b"BSShaderTextureSet"]
            )
        if transparent:
            blocks.append(pack("iIiHB", -1, 0, -1, 0x00ED, 0))
            types.append(b"NiAlphaProperty")
        uniq = list(dict.fromkeys(types))
        n = len(types)
        return (
            b"Gamebryo File Format, Version 20.2.0.7\n"
            + pack("IBIII", 0x14020007, 1, 12, n, 100)
            + b"\1\0" * 3
            + pack("H", len(uniq))
            + b"".join(map(sized, uniq))
            + pack(f"{n}H{n}I", *(uniq.index(t) for t in types), *map(len, blocks))
            + pack("II", len(names), max(map(len, names)))
            + b"".join(map(sized, names))
            + pack("I", 0)
            + b"".join(blocks)
            + pack("II", 1, 0)
        )


def window(m, x, y, side):
    box = m.box
    box("beam", x, y, 134, 124, 10, 138)
    box("pane", x, y + 6 * side, 134, 102, 4, 116)
    for j in (-1, 0, 1):
        box("oak", x + 50 * j, y + 10 * side, 134, 6, 8, 120)
        box("oak", x, y + 10 * side, 134 + 56 * j, 110, 8, 6)
    for s in (-1, 1):
        box("brass", x, y + 15 * side, 134, 3, 3, 106, roll=0.48 * s)
    box("beam", x, y + 6 * side, 65, 144, 26, 10)


def house():
    m = Mesh()
    rng = random.Random(115)
    box = m.box
    for j in range(4):
        for i in range(12):
            box("rock", -484 + 88 * i, 0, -100 + 28 * j, 87, 800, 27)
    for i in range(12):
        z = 11 + 22 * i
        for s in (-1, 1):
            box("oak", s * 512, 0, z, 28, 802 + 24 * (i % 2), 21.5)
            box("oak", 0, 384 * s, z, 1060 + 28 * (i % 2), 28, 21.5)
    for s in (-1, 1):
        for x in (-506, -386, -80, 80, 386, 506):
            box("beam", x, 396 * s, 132, 24, 29, 274)
        for i in range(11):
            box("oak", 510 * s, 0, 274 + i * 22, 28, 744 - 66 * i, 22)
        for x in (-240, 240):
            window(m, x, 413 * s, s)
        box("beam", 0, s * 399, 256, 1130, 40, 30)
        for i in range(14):
            y = 18 + i * 33
            box("slate", 0, s * y, 546 - y * 0.7, 1170, 50, 18, -s * 0.51)
            for j in range(15 + i % 2):
                w = 37 if i % 2 and j in (0, 15) else 76
                x = -546 + j * 78 - (39 if i % 2 else 0)
                if w == 37:
                    x += 19 if j == 0 else -19
                box(
                    rng.choice(["tile", "shale", "slate", "slate", "slate"]),
                    x,
                    s * (y + 13),
                    549 - y * 0.7 + rng.uniform(-1, 1),
                    w,
                    38,
                    14,
                    -s * 0.52,
                )
        for x in (-580, -520, 520, 580):
            box("beam", x, s * 228, 370, 20, 574, 24, -s * 0.61)
        for x in (-465, 465):
            box("beam", x, s * 412, 231, 110, 12, 11, roll=0.5 if x < 0 else -0.5)
        for y in (-205, 205):
            box("beam", 533 * s, y, 137, 18, 115, 133)
            box("pane", 544 * s, y, 137, 8, 94, 110)
            for j in (-1, 0, 1):
                box("oak", 550 * s, y + j * 47, 137, 9, 6, 116)
                box("oak", 550 * s, y, 137 + 55 * j, 9, 100, 6)
            for j in (-1, 1):
                box("brass", 556 * s, y, 137, 4, 4, 100, angle=j * 0.48)
        for y in (-361, 0, 361):
            box("beam", 533 * s, y, 132, 20, 20, 280)
        box("beam", 529 * s, 0, 252, 32, 830, 28)
        for j in (-1, 1):
            box("beam", 531 * s, 182 * j, 385, 25, 488, 28, -0.61 * j)
            box("beam", 551 * s, 126 * j, 312, 23, 246, 18, -0.39 * j)
        for j in range(3):
            box("brass", 551 * s, 0, 367, 12, 9, 122, angle=j * math.pi / 3)
        box("beam", 573 * s, 0, 564, 129, 28, 26, roll=0.58 * s)
        box("brass", 623 * s, 0, 613, 53, 18, 14, roll=1.1 * s)
        for x in range(-540, 541, 90):
            box("beam", x, 424 * s, 222, 16, 91, 18, -s * 0.6)
    box("beam", 0, 0, 552, 1200, 44, 32)
    for i in range(15):
        box("rock", 360, 95, 292 + i * 22, 106, 108, 21)
    box("beam", 360, 95, 620, 130, 134, 26)
    for x in (-68, 68):
        box("oak", x, -421, 96, 20, 42, 210)
    box("beam", 0, -426, 196, 168, 50, 26)
    box("slate", 0, -459, 224, 292, 152, 17, 0.23)
    box("beam", 0, -532, 202, 302, 14, 16)
    for x in (-128, 128):
        box("beam", x, -507, 102, 17, 17, 207)
        box("brass", x, -507, 172, 20, 20, 12)
        box("rock", x, -507, 14, 36, 36, 36)
        box("oak", x, -462, 174, 14, 121, 13, 0.65)
    for s in (-1, 1):
        box("brass", s * 31, -452, 196, 72, 5, 5, roll=s * 0.27)
    return m


def interior():
    m = Mesh()
    b = m.box
    for y in range(-496, 512, 32):
        b("oak", 0, y, 268, 1552, 31.5, 8)
    for x in range(-760, 761, 190):
        b("beam", x, 0, 249, 20, 1024, 24)
        for s in (-1, 1):
            b("beam", x, s * 495, 126, 21, 22, 252)
    for y in (-493, 94, 493):
        b("beam", 0, y, 242, 1530, 20, 24)
    for x in (-607, -310, 310, 607):
        window(m, x, -490, 1)
    for x in (-512, 0, 512):
        window(m, x, 490, -1)
        for s in (-1, 1):
            b("beam", x + s * 76, 96, 110, 14, 32, 220)
        b("beam", x, 96, 220, 168, 32, 20)
    for x in (-255, 255):
        b("beam", x, 96, 127, 24, 40, 254)
    rng = random.Random(113)
    for x, y in ((-619, 452), (125, 450), (640, 450), (-576, -446)):
        for z in (12, 61, 110):
            b("oak", x, y, z, 143, 42, 6)
            for i in range(13):
                h = rng.randint(25, 40)
                color = rng.choice(["pine", "wine", "beam", "paper"])
                b(color, x - 60 + i * 10, y, z + 3 + h / 2, 9, 27, h)
                b("brass", x - 60 + i * 10, y, z + 10, 9, 28, 2)
        for side in (-1, 1):
            b("beam", x + 72 * side, y, 80, 8, 46, 160)
        b("beam", x, y, 160, 156, 49, 10)
    return m


def notes():
    """An open folio. Each mage draws one half of the same frost pattern."""
    m = Mesh()
    m.box("wine", 0, 0, 0, 58, 39, 1.2)
    for side, ink in [(-1, "pine"), (1, "beam")]:
        m.box("paper", side * 13.9, 0, 1, 27.4, 37, 0.8)
        for i in range(5):
            m.box(ink, side * 14, 15 - 1.3 * i, 1.45, 18 + (i * 3) % 5, 0.29, 0.08)
        for i in range(6):
            a = math.tau * i / 6
            u, v = math.cos(a), math.sin(a)

            def pen(x, y, c=u, d=v, side=side):
                return side * (14 + x * c - y * d), 1 + x * d + y * c, 1.52

            for path in [
                [(0, 0), (5, 1), (7, 0), (5, -1)],
                [(2, 0), (3, 2), (4, 2), (3, 0)],
            ]:
                m.quad(ink, *(pen(x, y) for x, y in path[:: int(-side)]))
    return m


def sketch():
    """A table for three below a north window, inked after the shared choice."""
    m = Mesh()
    for x in (-22, -14, -6):
        m.box("pine", x, -11.5, 0, 5, 5, 0.08)
        m.box("wine", x, -14.5, 0, 5.5, 0.6, 0.08)
    m.box("beam", -14, -7.4, 0, 23, 1.6, 0.08)
    for x in (5, 14, 23):
        m.box("pine", x, -11, 0, 0.6, 9, 0.08)
    for y in (-15, -11, -7):
        m.box("pine", 14, y, 0, 19, 0.5, 0.08)
    return m


def blanket():
    m = Mesh()
    for index in range(11):
        h = 18 + 4 * math.cos(index * 0.95)
        m.box("pine", 0, index * 10 - 50, h, 98, 11, 6)
        for side in (-1, 1):
            m.box("paper", side * 42, index * 10 - 50, h + 3, 4, 11, 2)
    for x in range(-45, 46, 5):
        m.box("paper", x, -60, 14, 2, 13, 2, angle=0.62)
    return m


def jewel():
    m = Mesh()
    for k in range(3):
        x, y, z, r = [(0, 0, 0, 5), (4, 1, -2, 2), (-4, -1, 1, 2)][k]

        def pt(i, h, s, k=k, x=x, y=y, z=z, r=r):
            a = math.tau * i / 6 + k * 0.3
            return x + s * r * math.cos(a), y + s * r * math.sin(a), z + h * r

        for i in range(6):
            a, b, c, d = (
                pt(i, -0.8, 0.83),
                pt(i + 1, -0.8, 0.83),
                pt(i + 1, 1, 1),
                pt(i, 1, 1),
            )
            m.quad("frost", a, b, c, d)
            m.parts["rim" if i % 3 == 1 else "frost"].extend(
                [(d, c, pt(0, 2.6, 0)), (b, a, pt(0, -2.9, 0))]
            )
    return m


def make(out):
    from PIL import Image

    rng = random.Random(77)
    tx = out / "textures/BSHome"
    tx.mkdir(exist_ok=True, parents=True)
    Image.new("RGBA", (64, 64), (128, 128, 255, 32)).save(tx / "wood_n.dds")
    for name, col in palette.items():
        im = Image.new("RGBA", (128, 128))
        for y in range(128):
            for x in range(128):
                g = 0.92 + rng.random() * 0.13
                if name in ("beam", "oak"):
                    g += 0.09 * math.sin(
                        y * 1.178 + 0.6 * math.sin(x * 0.098) + 0.3 * math.sin(y * 0.4)
                    ) + 0.06 * math.cos(y * 0.44)
                im.putpixel((x, y), tuple(min(255, int(g * q)) for q in col) + (255,))
        im.save(tx / (name + ".dds"))
    dest = out / "meshes/BSHome"
    dest.mkdir(exist_ok=True, parents=True)
    for name, model in [
        *((name, model) for name, model, _ in ward.models(Mesh)),
        ("Cottage", house()),
        ("Timber", interior()),
        ("Resonance", jewel()),
        ("Quilt", blanket()),
        ("Notes", notes()),
        ("Seats", sketch()),
    ]:
        # Load3D writes currentFade on the static's root when enabling the ward.
        (dest / (name + ".nif")).write_bytes(model.nif(fade_root=True))
