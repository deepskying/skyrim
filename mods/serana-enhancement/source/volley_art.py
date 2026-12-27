"""Separate luminous volley materials. Shared Seal and Hex remain untouched."""
from math import cos, sin, tau

import numpy as np
from materials import dds
from mesh import model


def segment(x, y, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = np.clip(((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(x - a[0] - t * dx, y - a[1] - t * dy)


def inscriptions(x, y):
    # Four different sigils with broken filaments between them.
    index = np.floor(x).astype(int) % 4
    u = x % 1 - .5
    axis = np.abs(u)
    cuts = [
        np.abs(axis - .19 * (1 - np.abs(y) / .34)) * .87,
        np.minimum(segment(axis, y, (0, .28), (.2, -.08)), segment(u, y, (0, .28), (0, -.32))),
        np.minimum(segment(axis, y, (.16, .27), (.16, -.27)), segment(u, y, (-.16, -.18), (.16, .18))),
        np.minimum(segment(axis, np.abs(y), (0, 0), (.16, .27)), segment(u, y, (0, -.32), (0, .32))),
    ]
    return np.minimum(np.choose(index, cuts), np.hypot(np.maximum(.29 - axis, 0), y) * 1.45)


def maps(color):
    n = 512
    y, x = (np.indices((n, n), dtype="f") + .5) / n
    distance = inscriptions(x * 4, (y - .5) * 1.25) / .034
    # The emissive tint follows the ink. Keep the softer halo in the alpha channel.
    ink = np.clip((1.3 - distance) * 1.65, 0, 1)
    halo = .70 * np.exp(-.44 * distance) + .30 * np.exp(-1.1 * distance)
    opacity = np.maximum(ink, halo)
    one = np.ones_like(x)
    glow = .48 + .52 * ink
    for tag, channels in (
        ("", (one * color[0], one * color[1], one * color[2], opacity)),
        ("_n", (.5 * one, .5 * one, one, .15 * one)),
        ("_g", (glow, glow, glow, one)),
    ):
        yield tag, dds(np.stack(channels, axis=-1))


def band_mesh():
    # Close the seam exactly, keeping eight full repeats around the circumference.
    def vertex(j, v):
        a = (j % 96) * tau / 96
        return (100 * cos(a), 100 * sin(a), 18 * (.5 - v)), (j / 12, v)

    for i in range(96):
        a, b, c, d = vertex(i, 0), vertex(i, 1), vertex(i + 1, 1), vertex(i + 1, 0)
        yield a, b, c
        yield a, c, d


def assets(folder):
    mesh = list(band_mesh())
    for name, color in (
        ("VolleyRed", (1, .035, .045)),
        ("VolleyPurple", (.56, .12, 1)),
        ("VolleyBand", (1, 1, 1)),
    ):
        for tag, data in maps(color):
            yield f"textures/{folder}/Magic/{name}{tag}.dds", data
        yield f"meshes/{folder}/Magic/{name}.nif", model(
            folder, name, name, mesh, color, 1.85, .88
        )
