"""Original tabletop props for the Arcanaeum scene."""

from math import cos, sin, tau

from geometry import Mesh
from ward import orbit


def sheet(index):
    m = Mesh()
    m.box("paper", 0, 0, 0, 16, 21, 0.28)
    ink = ["wine", "pine", "beam"][index]
    for i in range(5):
        m.box(ink, -0.6 if i == 4 else 0, -1 - i * 1.55, 0.18, 10 + (i % 3), 0.28, 0.05)
    if index == 0:
        for i in range(7):
            m.box(ink, 0, 2 + i, 0.18, 5 - i * 0.65, 0.94, 0.05)
    elif index == 1:
        for s in (-1, 1):
            m.box(ink, 2 * s, 4.5, 0.18, 5, 0.5, 0.05, 0, s * 0.6)
        m.box(ink, 0, 5, 0.18, 0.45, 7, 0.05)
    else:
        for s in (-1, 1):
            m.box(ink, 0, 5, 0.18, 8, 0.45, 0.05, 0, s * 0.88)
            m.box(ink, 0, 5 + s * 3, 0.18, 5, 0.4, 0.05)
    return m


def blossom():
    m = Mesh()
    m.box("pine", 0, -3, 0.25, 0.58, 13, 0.45)
    for s in (-1, 1):
        m.box("pine", s * 2, -3, 0.52, 5, 1.4, 0.5, 0, s * 0.6)
    for i in range(8):
        a = tau * i / 8
        m.box("wine", 3 * cos(a), 4 + 3 * sin(a), 0.74, 5, 1.9, 0.52, 0.15, a)
    m.box("brass", 0, 4, 1.2, 3, 3, 0.8)
    return m


def crystal():
    m = Mesh()
    orbit(m, "frost", 11, 0.45, 0.5, 36)
    orbit(m, "rim", 7, 0.25, 8, 36)
    for i in range(6):
        a = tau * i / 6
        for z, r, angle in [(4, 9, 0.5), (11, 4, 0.85)]:
            m.box("frost", r * cos(a), r * sin(a), z, 0.5, 0.5, 10, angle, a - tau / 4)
    return m


def create(out):
    folder = out / "meshes/BSCollege"
    folder.mkdir(parents=True, exist_ok=True)
    for i, model in enumerate([sheet(0), sheet(1), sheet(2), blossom(), crystal()]):
        (folder / f"Study{i}.nif").write_bytes(model.nif())
