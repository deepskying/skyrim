"""Two generations of the same ward. Coordinate offsets follow the local LAND samples."""

from itertools import pairwise
from math import atan2, cos, hypot, pi, sin, tau

# South-west first. Individual footings sit below grade.
stones = [
    (-384, -768, 72),
    (-768, 0, 64),
    (-384, 640, 16),
    (384, 640, 72),
    (768, 0, 24),
    (384, -768, -8),
]


def runes(m, ink, branch=False):
    # Draw both faces so the ward can be read from the porch and the path.
    for side in (-1, 1):

        def stroke(a, b, side=side):
            x, h = a
            dx, dz = b[0] - x, b[1] - h
            m.box(
                ink,
                x + dx / 2,
                side * (18.7 if branch else 18),
                h + dz / 2,
                hypot(dx, dz) + 0.7,
                1.1,
                1.65,
                0,
                atan2(dz, dx),
            )

        for line in (
            [
                [(-14, 104), (0, 90), (14, 104)],
                [(0, 90), (0, 64), (-10, 54), (0, 44), (10, 54), (0, 64)],
                [(-13, 42), (0, 29), (13, 42)],
            ]
            if branch
            else [
                [(0, 124), (0, 100)],
                [(-12, 112), (0, 124), (12, 112), (0, 100), (-12, 112)],
                [(-14, 94), (-6, 85), (-6, 71), (-14, 63)],
                [(14, 94), (6, 85), (6, 71), (14, 63)],
                [
                    (-12, 56),
                    (-16, 52),
                    (-16, 35),
                    (0, 20),
                    (16, 35),
                    (16, 52),
                    (12, 56),
                ],
            ]
        ):
            for a, b in pairwise(line):
                stroke(a, b)
    return m


def pillar(m):
    for material, z, w, d, h in [
        ("slate", -10, 65, 58, 52),
        ("rock", 14, 56, 46, 12),
        ("shale", 75, 43, 35, 118),
        ("slate", 133, 50, 43, 9),
        ("rock", 142, 43, 38, 10),
        ("snow", 149, 45, 39, 6),
    ]:
        m.box(material, 0, 0, z, w, d, h)
    for s in (-1, 1):
        m.box("slate", s * 22, 0, 74, 5, 37, 112)
        m.box("brass", 0, 0, 75 + s * 53, 47, 36, 2)
        m.box("snow", s * 23, 10 * s, 21, 11, 23, 5)
    m.box("snow", -6, 3, 153, 25, 26, 4)
    return runes(m, "frost")


def orbit(m, mat, radius, thick, z, n=96):
    for i in range(n):
        a = tau * (i + 0.5) / n
        m.box(
            mat,
            radius * cos(a),
            radius * sin(a),
            z,
            thick,
            2 * radius * sin(pi / n) + 0.14,
            0.55,
            0,
            a,
        )


def seal(m, r, mat, offset):
    orbit(m, mat, r, 1.3, 0)
    orbit(m, mat, r - 11, 0.65, 0)
    for i in range(48):
        a = offset + tau * i / 48
        m.box(
            mat,
            (r - 5) * cos(a),
            (r - 5) * sin(a),
            0,
            8 if i % 4 == 0 else 4,
            1.25,
            0.6,
            0,
            a,
        )
    for i in range(6):
        a = offset + tau * i / 6
        for s in (-1, 1):
            m.box(
                mat,
                (r - 22) * cos(a) - s * 5 * sin(a),
                (r - 22) * sin(a) + s * 5 * cos(a),
                0,
                21,
                1.6,
                0.6,
                0,
                a + s * 0.53,
            )
        m.box(mat, r * 0.44 * cos(a), r * 0.44 * sin(a), 0, 1.15, r * 1.52, 0.55, 0, a)
    return m


def halo(m):
    for r, z in ((64, 0), (48, 15), (27, 29)):
        orbit(m, "rim", r, 1, z, 48)
    for i in range(18):
        a = tau * i / 18
        m.box("rim", 54 * cos(a), 54 * sin(a), 12 + i % 5 * 6, 1, 1, 6)
    return m


def checks(m):
    for x in (-5, 5):
        m.box("wine", x - 2, 6, 0, 3, 0.8, 0.2, 0, -0.8)
        m.box("wine", x + 1, 7, 0, 6, 0.8, 0.2, 0, 0.82)
    return m


def canopy(m):
    # Six meridians converge above the roof. Each segment is a narrow light ribbon.
    for index, (x, y, z) in enumerate(stones):
        radius = hypot(x, y)

        def point(i, side, x=x, y=y, z=z, radius=radius):
            angle = i * pi / 48
            distance = cos(angle)
            return (
                x * distance - side * y / radius,
                y * distance + side * x / radius,
                z + 152 + (724 - z) * sin(angle),
            )

        for i in range(24):
            corners = [
                point(i, -1.2),
                point(i, 1.2),
                point(i + 1, 1.2),
                point(i + 1, -1.2),
            ]
            for order in (corners, corners[::-1]):
                m.quad("frost" if index % 2 == 0 else "rose", *order)
            if i % 3 == 1:
                m.box("rim", *point(i, 0), 4, 4, 9)
    orbit(m, "frost", 291, 2, 821)
    orbit(m, "rose", 264, 1.8, 830)
    orbit(m, "rim", 73, 2, 874)
    return m


def models(mesh):
    return [
        ("WatchStone", pillar(mesh()), (-34, -31, -38, 34, 31, 158)),
        ("LifeRune", runes(mesh(), "rose", True), (-20, -22, 15, 20, 22, 130)),
        ("Pulse", runes(mesh(), "rim"), (-20, -20, 15, 20, 20, 130)),
        ("WinterSeal", seal(mesh(), 110, "frost", 0), (-114, -114, -1, 114, 114, 1)),
        ("LifeSeal", seal(mesh(), 74, "rose", pi / 6), (-78, -78, -1, 78, 78, 1)),
        ("Confluence", halo(mesh()), (-66, -66, -1, 66, 66, 50)),
        ("Marks", checks(mesh()), (-10, 0, -1, 10, 12, 1)),
        ("Canopy", canopy(mesh()), (-800, -800, 110, 800, 680, 890)),
    ]


def place(obj, outside, H):
    for i, (x, y, z) in enumerate(stones):
        yaw = (0, 90, 180, 180, 270, 0)[i]
        outside(H + 0xA01, x, y, z, yaw, 0xA10 + i)
        outside(H + 0xA02, x, y, z, yaw, 0xA20 + i, disabled=True)
        outside(H + 0xA03, x, y, z, yaw, 0xA30 + i, disabled=True, scale=1.015)
        a = i * tau / 6
        dx, dy = round(104 * cos(a)), round(104 * sin(a))
        obj(H + 0x80C, dx, -164 + dy, 17, 0, 0xA50 + i, disabled=True, scale=0.55)
        obj(0x3B, dx, -164 + dy, 62, 0, 0xA60 + i)
    outside(H + 0xA08, 0, 0, 0, 0, 0xA82, disabled=True)
    # The entry ripple is above the ground, not a collision barrier.
    outside(H + 0xA06, 0, -628, 75, 0, 0xA40, disabled=True, scale=1.8)
    for key, base, height in [
        (0xA41, 0xA04, 4),
        (0xA42, 0xA05, 5),
        (0xA43, 0xA06, 64),
        (0xA44, 0x80C, 20),
    ]:
        obj(H + base, 0, -164, height, 0, key, disabled=True)
    for key, (x, y, z, yaw) in enumerate(
        [
            (-142, -164, 6, 90),
            (142, -164, 6, 270),
            (0, -164, 119, 0),
            (472, -295, 6, 180),
            (-34, -164, 6, 90),
            (34, -164, 6, 270),
            (360, -398, 94, 0),
            (0, -164, 44, 0),
            (282, -106, 0, 225),
            (233, -155, 5, 45),
        ],
        0xA45,
    ):
        obj(0x3B, x, y, z, yaw, key)
    obj(H + 0xA07, 425, -415, 65.8, 180, 0xA80, disabled=True)
    obj(H + 0x82E, 425, -415, 64, 180, 0xA81, disabled=True)
