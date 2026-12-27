"""Rigid SSE meshes oriented along local +Z. Scene animation is done by the DLL."""

from math import tau, sin, cos
from mesh import model
from materials import textures

FOLDER = "SeranaNocturne"


def surface(fn, cols, rows, repeat=1):
    def vertex(i, j):
        u, v = i / cols, j / rows
        return fn(u * tau, v), (u * repeat, v)

    for j in range(rows):
        for i in range(cols):
            a, b, c, d = (
                vertex(i, j),
                vertex(i + 1, j),
                vertex(i + 1, j + 1),
                vertex(i, j + 1),
            )
            yield a, b, c
            yield a, c, d


def disk():
    v = [
        ((x * 100, y * 100, 0), ((1 + x) / 2, (1 + y) / 2))
        for x, y in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    ]
    return [(v[0], v[1], v[2]), (v[0], v[2], v[3])]


def coil(radius, width, height, turns, offset):
    def profile(a, t):
        phase = t * tau * turns + offset
        r = radius + width * cos(a)
        return r * cos(phase), r * sin(phase), height * (t - 0.5) + width * sin(a)

    return list(surface(profile, 7, 60))


def spindle(width, length, sweep=0, twist=0):
    def profile(a, t):
        phase = t * tau * twist
        r = width * (0.006 + sin(t * 3.14159) ** 0.72)
        d = sweep * sin(t * 3.14159)
        return (
            r * cos(a) + d * cos(phase),
            r * sin(a) + d * sin(phase),
            length * (t - 0.5),
        )

    return list(surface(profile, 12, 28))


def geometry():
    yield "Seal", "Seal", disk(), 0.92, (1, 0.61, 1)
    yield "Hex", "Hex", disk(), 0.92, (1, 0.07, 0.1)
    yield "Bolt", "Void", spindle(6, 47) + coil(7, 1.1, 36, 1.5, 0), 1, (0.58, 0.22, 1)
    yield "Spear", "Void", spindle(10, 112) + coil(12, 1.7, 74, 2, 0) + coil(
        12, 1.7, 74, 2, 3.14
    ), 1, (0.42, 0.38, 1)
    yield "Soul", "Wisp", spindle(9, 54, 8, 0.7) + spindle(5, 62, -12, 0.8), 0.84, (
        0.28,
        0.77,
        1,
    )
    yield "Smoke", "Wisp", spindle(49, 188, 10, 0.6) + coil(48, 12, 120, 2, 0), 0.64, (
        0.44,
        0.18,
        0.89,
    )
    yield "Stream", "Pulse", spindle(0.005, 1, 0.013, 2) + spindle(
        0.003, 1, -0.01, 2
    ), 1, (1, 0.035, 0.065)
    yield "Drop", "Pulse", spindle(5, 15), 1, (1, 0.048, 0.069)
    yield "Shell", "Pulse", spindle(68, 202) + coil(63, 2, 100, 2, 0), 0.28, (
        1,
        0.04,
        0.1,
    )
    yield "BloodChain", "Pulse", coil(50, 4, 130, 2, 0) + coil(54, 3, 130, -2, 1), 1, (
        1,
        0.055,
        0.08,
    )
    yield "Chain", "Void", coil(52, 4, 130, 2, 0) + coil(55, 3, 120, -2, 1), 1, (
        0.63,
        0.11,
        0.9,
    )


def assets():
    import volley_art
    yield from volley_art.assets(FOLDER, disk)
    yield from textures(FOLDER, ["Void", "Wisp", "Pulse", "Seal", "Hex"])
    for name, mat, mesh, alpha, color in geometry():
        yield f"meshes/{FOLDER}/Magic/{name}.nif", model(
            FOLDER, name, mat, mesh, color, 0.91, alpha
        )
