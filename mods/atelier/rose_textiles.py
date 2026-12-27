"""Seamless woven damask, metal and velvet maps for the Rose fitting."""

import sys
from math import cos, pi, sin
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "heirlooms"))
from build import dds

out = Path(__file__).parent / "build/Rose/textures/Atelier/Rose"
out.mkdir(parents=True, exist_ok=True)
palette = {
    "Onyx": ((27, 24, 34), (49, 42, 55), 52),
    "Scarlet": ((111, 5, 24), (162, 18, 38), 67),
    "Garnet": ((83, 4, 19), (122, 8, 27), 66),
    "Satin": ((39, 32, 46), (44, 37, 49), 75),
    "Gold": ((206, 151, 87), (251, 220, 147), 150),
    "Ruby": ((175, 4, 34), (240, 35, 61), 131),
    "Petal": ((148, 6, 31), (193, 12, 34), 42),
    "Edge": ((194, 28, 49), (255, 73, 92), 55),
}
size = 1024
mask = Image.new("L", (size, size))
d = ImageDraw.Draw(mask)


def spray(x, y, r, angle):
    def pt(a, b):
        return (
            x + r * (a * cos(angle) - b * sin(angle)),
            y + r * (a * sin(angle) + b * cos(angle)),
        )

    for side in [-1, 1]:
        arc = [
            pt(
                side * (0.24 + 0.21 * cos(t) * (0.98 - t * 0.085)),
                0.43 + 0.25 * sin(t) * (0.98 - t * 0.085),
            )
            for t in np.linspace(-3.14, 5.1, 64)
        ]
        d.line([pt(0, 0), pt(0.07 * side, 0.26)] + arc, 212, 7)
        for i in range(5):
            base = 0.12 + 0.113 * i
            w = 0.12 + 0.19 * sin(i * 0.7)
            d.polygon(
                [
                    pt(side * (0.03 + w * t), base + 0.18 * t + 0.067 * h * sin(t * pi))
                    for h in (1, -1)
                    for t in np.linspace(0.5 - 0.5 * h, 0.5 + 0.5 * h, 16)
                ],
                165,
            )
        d.line(
            [
                pt(side * (0.30 + 0.14 * sin(t * pi)), 0.58 + 0.37 * t)
                for t in np.linspace(0, 1, 16)
            ],
            125,
            5,
        )
    d.polygon([pt(0, 1.02), pt(-0.105, 0.79), pt(0, 0.49), pt(0.105, 0.79)], 215)


for x in (0, 512, 1024):
    for y in (0, 512, 1024):
        for i in range(4):
            spray(x, y, 248, i * pi / 2)
        for i in range(4):
            spray(x + 256, y + 256, 165, i * pi / 2 + pi / 4)
pattern = np.array(mask, dtype="f") / 255
y, x = np.mgrid[0:size, 0:size]
noise = np.random.default_rng(72).standard_normal((size, size)).astype("f")
weave = np.sin((x + y) * pi / 2) * 0.03 + noise * 0.023
for name, (base, high, gloss) in palette.items():
    relief = pattern.copy()
    if name in ("Gold", "Satin", "Garnet"):
        relief *= 0.13
    if name in ("Petal", "Edge", "Ruby"):
        relief = (0.5 - 0.5 * np.cos(2 * pi * y / size)) ** 0.8
        if name == "Petal":
            relief *= 0.7 + 0.22 * np.sin(14 * pi * x / size)
    if name == "Gold":
        relief = 0.38 + 0.25 * np.cos(2 * pi * x / size) + noise * 0.05
    color = np.array(base) + relief[:, :, None] * (np.array(high) - np.array(base))
    color *= 1 + weave[:, :, None]
    im = Image.fromarray(color.clip(0, 255).astype("uint8")).convert("RGBA")
    (out / (name + ".dds")).write_bytes(dds(im))

    def slope(ax, relief=relief):
        return (
            128 + 35 * (np.roll(relief, -1, ax) - np.roll(relief, 1, ax)) + weave * 57
        )

    normal = np.stack(
        [slope(1), slope(0), np.full_like(pattern, 253), gloss + relief * 42], axis=2
    )
    (out / (name + "_n.dds")).write_bytes(
        dds(Image.fromarray(normal.clip(0, 255).astype("uint8")))
    )
