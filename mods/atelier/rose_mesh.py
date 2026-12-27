"""Original Rose Queen garment. Run in Blender with PyNifly enabled.
All surfaces are authored here in Skyrim units. Only bind transforms come from the local skeleton.
"""

import itertools
from collections import defaultdict
from math import cos, exp, pi, sin
from pathlib import Path

import numpy as np
from io_scene_nifly.pyn.pynifly import NifFile, PynBufferTypes, SkyPartition
from mathutils import Vector as V

base = Path(__file__).resolve().parent / "build"
out = base / "Rose/meshes/Atelier/Rose"
out.mkdir(parents=True, exist_ok=True)
folder = (
    next((Path.home() / "Desktop/games/+skyrim/MO2/mods").glob("*-SeranaNocturne"))
    / "meshes/serananocturne/appearance"
)
rig = NifFile(str(folder / "qt378.nif"))
ref = rig.shape_dict["3BA1"]
tau = 2 * pi


def lerp(a, b, t):
    return a + (b - a) * t


def smooth(x):
    t = min(1, max(0, x))
    return t * t * (3 - 2 * t)


def line(profile, z):
    for a, b in itertools.pairwise(profile):
        if z <= b[0]:
            t = max(0, (z - a[0]) / (b[0] - a[0]))
            return [lerp(l, r, t) for l, r in zip(a[1:], b[1:])]
    return profile[-1][1:]


pel = "NPC Pelvis [Pelv]"
sp = "NPC Spine [Spn0]"
sp1 = "NPC Spine1 [Spn1]"
sp2 = "NPC Spine2 [Spn2]"


def limb(side, k):
    s = "L" if side < 0 else "R"
    return (
        "NPC "
        + s
        + " "
        + k
        + " ["
        + s
        + {
            "Thigh": "Thg",
            "Calf": "Clf",
            "UpperArm": "Uar",
            "Forearm": "Lar",
            "Hand": "Hnd",
            "Clavicle": "Clv",
        }[k]
        + "]"
    )


def blend(b1, b2, t):
    return {b1: 1 - t, b2: t}


def gown(p):
    x, _y, z = p
    if z >= 94:
        return {sp2: 1}
    if z >= 85:
        return blend(sp1, sp2, smooth((z - 85) / 9))
    if z >= 78:
        return blend(sp, sp1, smooth((z - 78) / 7))
    if z >= 68:
        return blend(pel, sp, smooth((z - 68) / 10))
    a = 0.5 + 0.44 * max(-1, min(1, x / 9))
    c = 0.69 * smooth((41 - z) / 22)
    move = 0.85 * smooth((68 - z) / 23)
    wt = {pel: 1 - move}
    for side, k in [(-1, 1 - a), (1, a)]:
        wt[limb(side, "Thigh")] = move * k * (1 - c)
        wt[limb(side, "Calf")] = move * k * c
    return wt


def arm(side, z):
    if z >= 100:
        return blend(
            limb(side, "UpperArm"), limb(side, "Clavicle"), 0.76 * smooth((z - 100) / 9)
        )
    if z >= 81:
        return blend(
            limb(side, "Forearm"), limb(side, "UpperArm"), smooth((z - 81) / 10)
        )
    return blend(limb(side, "Hand"), limb(side, "Forearm"), smooth((z - 71) / 7))


groups = {}


def surface(mat, m, n, fn, wt=gown, uv=lambda u, v: (u, v), flip=False):
    pos, tri, tex, weights = groups.setdefault(mat, ([], [], [], []))
    start = len(pos)
    for j in range(n + 1):
        v = j / n
        for i in range(m + 1):
            u = i / m
            p = V(fn(u, v))
            pos.append(tuple(p))
            tex.append(uv(u, v))
            weights.append(wt(p))
            if i < m and j < n:
                a = start + j * (m + 1) + i
                b = a + m + 1
                tri.extend(
                    [(a, b, a + 1), (a + 1, b, b + 1)]
                    if flip
                    else [(a, a + 1, b), (a + 1, b + 1, b)]
                )


def tube(path, r, mat="Gold", wt=gown, sides=6):
    pts = [V(q) for q in path]
    frames = []
    axis = V((0, 1, 0))
    for i, p in enumerate(pts):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if abs(axis.dot(t)) > 0.97:
            axis = V((0, 0, 1)) if abs(t.z) < 0.9 else V((1, 0, 0))
        b = t.cross(axis).normalized()
        axis = b.cross(t).normalized()
        frames.append((axis, b))

    def fn(u, v):
        i = round(v * (len(pts) - 1))
        a, b = frames[i]
        return pts[i] + (cos(u * tau) * a + sin(u * tau) * b) * (
            r(v) if callable(r) else r
        )

    surface(mat, sides, len(pts) - 1, fn, wt)


def seq(n):
    return [i / n for i in range(n + 1)]


def gem(p, r, wt, mat="Ruby", sides=8):
    p = V(p)

    def fn(u, v):
        h = 0.008 + 0.992 * (1 - abs(v * 2 - 1))
        return p + V(
            (r[0] * cos(tau * u) * h, r[1] * sin(tau * u) * h, r[2] * (2 * v - 1))
        )

    surface(mat, sides, 2, fn, wt)


def leaf(p, q, bend, w, mat, wt):
    p, q, bend = V(p), V(q), V(bend)
    direction = (q - p).normalized()
    side = direction.cross(V((0, 1, 0))).normalized()

    def fn(u, v):
        k = sin(pi * v) ** 0.69 + 0.004
        return p.lerp(q, v) + k * (
            side * w * (2 * u - 1) + bend * (1 - 0.6 * abs(2 * u - 1))
        )

    surface(mat, 4, 8, fn, wt)
    tube([fn(0.5, t) for t in seq(8)], 0.047, "Gold", wt, 4)


def rose(p, r, axis, wt):
    p = V(p)
    axis = V(axis).normalized()
    right = axis.cross(V((0, 0, 1))).normalized()
    up = right.cross(axis)
    gem(p, (r * 0.63, r * 0.57, r * 0.64), wt, "Garnet", 12)
    for row, (count, radius, depth, width) in enumerate(
        [
            (4, 0.27, 0.92, 1.15),
            (5, 0.49, 0.82, 0.94),
            (6, 0.74, 0.63, 0.77),
            (7, 0.97, 0.36, 0.65),
        ]
    ):
        for j in range(count):
            a = tau * j / count + row * 1.18 + 0.13 * sin(3 * j + row)

            def fn(u, v, a=a, width=width, radius=radius, depth=depth, j=j):
                f = u * 2 - 1
                angle = a + width * f + 0.5 * (1 - v)
                radial = right * cos(angle) + up * sin(angle)
                k = radius * (0.26 + 0.7 * v + 0.18 * (v**5) - 0.2 * f * f + 0.12 * f)
                h = (
                    depth * (0.1 + 0.93 * v)
                    - 0.37 * f * f * v
                    - 0.09 * v**7
                    + 0.085 * sin(6 * f + 2 * j) * v**3
                )
                return p + r * (radial * k + axis * h)

            surface("Petal", 10, 6, fn, wt, flip=True)
            tube([fn(t, 1) for t in seq(10)], r * 0.007, "Edge", wt, 4)
    for j in range(7):
        a = tau * j / 7 + 0.15
        d = right * cos(a) + up * sin(a)
        leaf(
            p + r * 0.52 * d,
            p + r * (1.19 + 0.2 * (j % 2)) * d,
            r * 0.13 * axis,
            r * 0.22,
            "Garnet" if j % 2 else "Gold",
            wt,
        )


# Cinched princess seams. The bodice is closed all the way to the stock collar.
body = [
    (65, 12.1, 7.7, -3.2),
    (71, 12, 7.7, -3),
    (76, 10.8, 7.9, -1.9),
    (81, 8.9, 6.7, -0.4),
    (85, 7.85, 5.9, 0.15),
    (90, 8.65, 6.9, 0.15),
    (94, 10, 8, -0.15),
    (98, 11.2, 9, -0.12),
    (101, 11.65, 8.8, -0.61),
    (105, 13, 7.6, -1.95),
    (107, 13.9, 6.3, -2.6),
    (109, 12, 5.3, -3),
    (111, 8.3, 4.7, -3),
    (112.6, 4.95, 4.4, -3),
    (115.5, 4.6, 4.25, -3),
]


def torso(a, z, extra=0):
    rx, ry, y = line(body, z)
    lift = exp(-(((z - 98) / 5.1) ** 2)) * max(0, cos(a)) ** 2
    return V(
        (
            -(rx + extra) * sin(a),
            y
            + (ry + extra) * cos(a)
            + lift * (1.38 - 1.7 * exp(-((sin(a) / 0.27) ** 2))),
            z,
        )
    )


surface(
    "Onyx",
    88,
    56,
    lambda u, v: torso(tau * u, 65 + 50.5 * v),
    uv=lambda u, v: (5 * u, 3.3 * v),
)
for side in [-1, 1]:
    for angle in [0.49, 1.17, 2.24, 2.8]:
        tube([torso(side * angle, 70 + 37 * t, 0.07) for t in seq(37)], 0.115, "Satin")

    def lapel(u, v, side=side):
        return torso(
            side * (0.035 + 1.07 * v**1.23 + 0.35 * u * v),
            91 + 16 * v - 1.6 * u * v,
            0.32,
        )

    surface("Scarlet" if side > 0 else "Satin", 5, 32, lapel, flip=side < 0)
    for u in [0, 1]:
        tube([lapel(u, t) for t in seq(32)], 0.096)
    tube([torso(side * (0.035 + 0.18 * t), 90 + 22 * t, 0.16) for t in seq(28)], 0.082)
    # Back lacing over the velvet spine.
    for j in range(9):
        z = 76 + 2.37 * j
        tube(
            [
                torso(pi + side * (0.29 - 0.58 * t), z + 2.37 * t, 0.32 + 0.13 * side)
                for t in seq(8)
            ],
            0.152,
            "Ruby",
        )
        gem(torso(pi + side * 0.29, z, 0.32), (0.23, 0.17, 0.23), gown, "Gold")


# Scalloped fan collar
def collar(u, v):
    a = 0.29 + u * (tau - 0.58)
    k = sin(pi * u) ** 0.52
    z = 110 + v * (3.6 + k * 9.1 + 1.25 * cos(u * tau * 10))
    rad = 4.55 + v**1.6 * (3.6 + 2 * k) + 0.47 * v * cos(u * 10 * tau)
    return V((-rad * sin(a), -3 + rad * cos(a) - v * 4.9, z))


surface("Garnet", 100, 14, collar, uv=lambda u, v: (u * 4, v))
for u in seq(10):
    tube([collar(u, t) for t in seq(14)], 0.12)
tube([collar(t, 1) for t in seq(100)], 0.145)
for radius, mat in [(1.84, "Gold"), (1.35, "Ruby")]:
    gem(
        (0, 2.52 + (mat == "Ruby") * 0.46, 109.65),
        (radius, 0.91, 1.52 * radius),
        gown,
        mat,
        4,
    )


# Overlapping cutaway trains with individual pointed petal tips.
def skirt(a, z, extra=0):
    x, y, c = line(
        [
            (0, 26, 23, -4),
            (18, 21.5, 18.7, -4),
            (38, 16.7, 14, -3.6),
            (57, 13.6, 10, -3.3),
            (68, 12.7, 8.3, -3.1),
            (75, 11.15, 8, -2.1),
            (79, 9.7, 7.35, -1.03),
        ],
        z,
    )
    fold = (0.09 + 1.14 * smooth((72 - z) / 58)) * (
        sin(12 * a + z * 0.028) + 0.29 * sin(23 * a)
    )
    return V((-(x + extra + fold) * sin(a), c + (y + extra + fold) * cos(a), z))


surface(
    "Garnet",
    96,
    38,
    lambda u, v: skirt(tau * u, 10 + v * 66, -0.4),
    uv=lambda u, v: (u * 8, v * 3.5),
)
for ring in range(3):
    for j in range(10):
        phi = tau * (j + 0.5 * (ring % 2)) / 10

        def petal(u, v, ring=ring, j=j, phi=phi):
            k = u * 2 - 1
            end = 1.6 + ring * 11.4 + 2.3 * sin(j * 4.1 + ring) + 16 * abs(k) ** 1.15
            z = lerp(74 - 8 * ring, end, v)
            a = phi + k * (0.29 + 0.104 * sin(v * pi)) + 0.064 * v * sin(2 * phi)
            d = (
                0.16
                + ring * 0.46
                + v**3 * (2.2 + ring * 0.61)
                + 0.50 * cos(pi * k / 2) * v
            )
            return skirt(a, z, d - (0.4 + 2.25 * v**2) * abs(sin(a)) ** 1.7 * ring / 2)

        surface(
            "Scarlet" if ring != 1 else "Garnet",
            12,
            20,
            petal,
            uv=lambda u, v: (u, 2.7 * v),
            flip=True,
        )
        tube(
            [petal(u, 1) for u in seq(18)],
            0.098,
            "Gold" if ring == 2 else "Ruby",
            sides=5,
        )
        if ring == 2:
            tube([petal(0.5, t) for t in seq(20)], 0.063, "Ruby", sides=4)
            gem(petal(0.5, 1), (0.24, 0.24, 0.83), gown, "Gold")
for side in [-1, 1]:

    def panel(u, v, side=side):
        a = lerp(-0.12 + 0.15 * v + 1.43 * v**1.84, pi - 0.006 - 0.6 * v**3, u)
        z = lerp(78, 14.6 + 6.2 * cos(u * tau) + 3 * cos(u * 3 * tau), v)
        return skirt(
            side * a + 0.56 * (1 - v) ** 1.6 * (1 - u),
            z,
            0.51 + v * (5.45 - 0.48 * side) + v**3 * (3.8 + 1.05 * sin(5 * u * pi)),
        )

    surface("Onyx", 48, 48, panel, uv=lambda u, v: (3 * u, 4 * v), flip=side > 0)
    for u in [0, 1]:
        tube([panel(u, t) for t in seq(48)], 0.124)
    tube([panel(u, 1) for u in seq(48)], 0.144)
    tube(
        [panel(0.044 + 0.009 * sin(t * 22), t) for t in seq(48)], 0.066, "Gold", sides=4
    )
# Hip chains with suspended drops
for i in range(3):

    def chain(t, i=i):
        a = 0.72 - 3.95 * t
        z = 76 - (9 + 5 * i) * sin(pi * t)
        return skirt(a, z, 1.1 + (78 - z) * 0.097)

    tube([chain(t) for t in seq(80)], 0.086)
    for j in range(31):
        p = chain(j / 30)
        gem(p, (0.214, 0.214, 0.26), gown, "Gold", 5)
for side in [-1, 1]:

    def sleeve(u, v, side=side):
        z = 70.7 + v * 37.5
        x, y, r = line(
            [
                (70.7, 29.65, 2, 2.98),
                (76, 27.15, 0.98, 2.98),
                (83, 23.3, -2.35, 3.84),
                (87, 21.8, -4.1, 3.72),
                (99, 14.7, -4.3, 4.38),
                (105, 12.5, -4.6, 4.35),
                (108.2, 11.8, -4.25, 3.6),
            ],
            z,
        )
        return V((side * x - r * sin(u * tau), y + r * cos(u * tau), z))

    def aw(p, side=side):
        return arm(side, p.z)

    surface("Onyx", 32, 32, sleeve, aw, uv=lambda u, v: (2 * u, 2.4 * v))
    for v in [0, 0.065, 0.38, 0.44, 0.78]:
        tube([sleeve(t, v) for t in seq(32)], 0.16, "Gold", aw)

    # Drapes hang from the elbow, with an independent crimson lining.
    def dw(p, side=side):
        return arm(side, 85.8)

    def drape(u, v, side=side):
        a = tau * u
        r = 3.9 + 2.6 * v + 0.38 * sin(a * 6)
        x = side * (22 + v * 6.7)
        y = -4.0 - 4.5 * v
        return V(
            (
                x - r * sin(a),
                y + (4 + 4.8 * v) * cos(a),
                87 - v * (45 - 6.2 * side * sin(a) + 1.4 * cos(3 * a)),
            )
        )

    for i, j, mat in [(0, 0.5, "Onyx"), (0.5, 1, "Scarlet")]:
        surface(
            mat,
            28,
            28,
            lambda u, v, i=i, j=j, side=side: drape(
                lerp(i, j, u) if side < 0 else 1 - lerp(i, j, u), v
            ),
            dw,
            uv=lambda u, v: (u * 1.38, 3 * v),
            flip=side < 0,
        )
    tube([drape(t, 1) for t in seq(56)], 0.135, "Gold", dw)

    def vine(t, side=side):
        return drape((-side * (0.092 + 0.041 * sin(10 * t))) % 1, 0.53 + 0.46 * t)

    tube([vine(t) for t in seq(44)], 0.13, "Gold", dw)
    for j in range(8):
        p = vine(j * 0.117)
        leaf(
            p, p + V((side * (-1) ** j * 1.8, 0.45, 2.8)), (0, 0.4, 0), 0.54, "Gold", dw
        )
    p = drape(0.75 if side > 0 else 0.25, 1)
    gem(p + V((0, 0, -1)), (0.45, 0.45, 1.42), dw, "Gold")

    # Shoulder rosettes and spikes
    def sw(p, side=side):
        return arm(side, 105.8)

    for j in range(4):
        p = V((side * 13, 1 - j * 2, 104))
        leaf(
            p,
            p + V((side * (8 + j * 0.44), -1, -5 + j * 1.37)),
            (0, 1.55, 0.3),
            2.1,
            "Satin",
            sw,
        )
    rose((side * 14.15, 1.3, 105.9), 5.93, (side * 0.38, 1, 0.35), sw)
rose(skirt(0.72, 76, 2.22), 5.15, (-0.45, 1, 0.08), gown)
# Branches growing up the fitted waist
for sign in [-1, 1]:
    for j in range(7):
        p = torso(sign * (0.92 + 0.065 * sin(j * 1.52)), 77 + 2.32 * j, 0.22)
        leaf(
            p,
            p + V((sign * (-1) ** j * 1.75, 0.85, 2.6)),
            (0, 0.18, 0),
            0.41,
            "Gold",
            gown,
        )
    tube(
        [
            torso(sign * (0.92 + 0.065 * sin(7 * t * 1.52)), 77 + 16.24 * t, 0.25)
            for t in seq(35)
        ],
        0.094,
    )
for side in [-1, 1]:
    tube(
        [
            skirt(
                pi + side * (0.04 + 0.039 * sin(t * 12)), 77 - 28 * t, 2.05 + 2.54 * t
            )
            for t in seq(36)
        ],
        0.158,
        "Ruby",
    )

# Rear lacing knot and open loops
for sign in (-1, 1):

    def loop(t, sign=sign):
        a = pi + sign * 0.38 * sin(pi * t)
        return skirt(a, 76 + 1.5 * sin(t * tau), 1.45 + 0.36 * sin(pi * t))

    tube([loop(t) for t in seq(24)], 0.18, "Ruby")
gem(skirt(pi, 76, 1.52), (0.73, 0.6, 0.87), gown, "Gold")


def normals(pos, tri):
    v = np.array(pos)
    a, b, c = v[np.array(tri)].transpose(1, 0, 2)
    flat = np.cross(b - a, c - a)
    n = np.zeros_like(v)
    for k in range(3):
        np.add.at(n, np.array(tri)[:, k], flat)
    l = np.linalg.norm(n, axis=1)
    n[l < 1.0e-9] = [0, 0, 1]
    n /= np.linalg.norm(n, axis=1)[:, None]
    return list(map(tuple, n.tolist()))


def export():
    file = NifFile()
    path = out / "ThornQueen.nif"
    file.initialize("SKYRIMSE", str(path))
    for mat, (pos, tri, uv, weights) in groups.items():
        print(mat, len(pos), len(tri), flush=True)
        assert max(len(pos), len(tri)) < 65535
        sh = file.createShapeFromData(
            "RQ_" + mat,
            pos,
            tri,
            uv,
            normals(pos, tri),
            use_type=PynBufferTypes.BSTriShapeBufType,
        )
        sh.skin()
        bybone = defaultdict(list)
        for i, ws in enumerate(weights):
            entries = sorted(
                [(v, k) for k, v in ws.items() if v > 0.0001], reverse=True
            )[:4]
            total = sum(v for v, k in entries)
            for v, k in entries:
                bybone[k].append((i, v / total))
        for k in bybone:
            sh.add_bone(k, rig.nodes[k].global_transform)
        for k, values in bybone.items():
            sh.set_skin_to_bone_xform(k, ref.get_shape_skin_to_bone(k))
            sh.setShapeWeights(k, values)
        sh.set_partitions([SkyPartition(32, 257, name="SBP_32_BODY")], [32] * len(tri))
        props = sh.shader.properties
        props.Shader_Flags_2 |= 16
        props.Glossiness = 64 if mat in ["Gold", "Ruby"] else 21
        props.Spec_Str = 1.15 if mat in ["Gold", "Ruby"] else 0.32
        sh.save_shader_attributes()
        for k, end in [("Diffuse", ".dds"), ("Normal", "_n.dds")]:
            sh.set_texture(k, "textures\\Atelier\\Rose\\" + mat + end)
    file.save()
    # Inventory uses a centered, unskinned miniature instead of the worn skeleton.
    model = NifFile()
    model.initialize("SKYRIMSE", str(out / "ThornQueenGO.nif"))
    for mat, (pos, tri, uv, weights) in groups.items():
        points = [(x * 0.36, y * 0.36, (z - 62) * 0.36) for x, y, z in pos]
        sh = model.createShapeFromData(
            "Display_" + mat,
            points,
            tri,
            uv,
            normals(pos, tri),
            use_type=PynBufferTypes.BSTriShapeBufType,
        )
        sh.shader.properties.Shader_Flags_2 |= 16
        sh.shader.properties.Spec_Str = 0.4
        sh.save_shader_attributes()
        for k, end in [("Diffuse", ".dds"), ("Normal", "_n.dds")]:
            sh.set_texture(k, "textures\\Atelier\\Rose\\" + mat + end)
    model.save()
    check = NifFile(str(path))
    assert len(check.shapes) == len(groups)
    for s in check.shapes:
        assert s.shader.properties.Shader_Flags_2 & 16
        w = np.zeros(len(s.verts))
        for k, pairs in s.bone_weights.items():
            for idx, weight in pairs:
                w[idx] += weight
            assert s.get_shape_skin_to_bone(k)
        print(
            s.name,
            len(s.verts),
            len(s.tris),
            s.textures["Diffuse"],
            w.min(),
            w.max(),
            flush=True,
        )
        assert np.max(abs(w - 1)) < 0.002 and s.partitions[0].id == 32
        assert all(
            (base / "Rose" / s.textures[k]).exists() for k in ("Diffuse", "Normal")
        )


export()
