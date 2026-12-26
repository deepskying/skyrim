"""Tileable SSE material generator. BGRA8 with full mip chains."""

import struct
import numpy as np
from PIL import Image


def dds(image):
    n = len(image)
    levels = n.bit_length()
    head = struct.pack(
        "<31I",
        124,
        0x2100F,
        n,
        n,
        n * 4,
        0,
        levels,
        *([0] * 11),
        32,
        65,
        0,
        32,
        0xFF0000,
        0xFF00,
        255,
        0xFF000000,
        0x401008,
        0,
        0,
        0,
        0,
    )
    im = Image.fromarray(np.clip(image * 255, 0, 255).astype("uint8"))
    chunks = [b"DDS ", head]
    for i in range(levels):
        chunks.append(im.tobytes("raw", "BGRA"))
        if im.width > 1:
            im = im.resize((im.width // 2, im.height // 2), Image.Resampling.BOX)
    return b"".join(chunks)


def maps(name):
    n = 1024 if name in ("Moon", "Seal", "Hex") else 512
    y, x = (np.indices((n, n), dtype="f") + 0.5) / n
    u, v = x * np.pi * 2, y * np.pi * 2
    r = np.hypot(x - 0.5, y - 0.5) * 2
    a = np.arctan2(y - 0.5, x - 0.5)
    sin, cos = np.sin, np.cos
    rng = np.random.default_rng(679)
    clouds = np.zeros_like(x)
    for k in (2, 4, 8, 16, 32, 64, 128):
        for j in range(4):
            b, c = rng.integers(-k, k + 1, 2)
            clouds += sin(float(b) * u + float(c) * v + rng.random() * 6.28) / (
                4 * k**0.43
            )
    vein = np.exp(-12 * abs(sin(7 * u + sin(v * 2) + clouds * 3)))
    t = 0.38 + 0.32 * clouds + 0.5 * vein
    alpha = np.ones_like(r)
    low, high = (0.08, 0.002, 0.024), (1, 0.08, 0.115)
    glow = 0.55 * t
    if name == "Moon":
        t = 0.52 + clouds * 0.48 + 0.22 * sin(6 * r + clouds)
        for _ in range(60):
            d = np.hypot(x - rng.random(), y - rng.random()) / rng.uniform(0.008, 0.115)
            t += 0.17 * np.exp(-65 * (d - 1) ** 2) - 0.24 * np.exp(-3 * d * d)
        glow = 0.32 * t + 0.72 * np.exp(-60 * abs(r - 1)) + 0.18 * vein
    elif name == "Membrane":
        ribs = np.exp(-40 * abs(sin(14 * a + sin(4 * r) + clouds * 0.3)))
        t = 0.18 + 0.18 * clouds + 0.44 * ribs + 0.12 * vein
        glow = 0.1 * t
    elif name in ("Seal", "Hex"):
        # Broken concentric inscriptions and a six pointed star in a transparent disc.
        z = (a * 24 / np.pi + 0.5) % 1 - 0.5
        h = (r - 0.815) * 9
        sign = np.where(sin(5 * a) > 0, 1, -1)
        glyph = np.minimum(abs(z + 0.23), abs(z - 0.3 * h * sign))
        glyph = np.minimum(glyph, abs(abs(h) - 0.42) + np.maximum(abs(z) - 0.23, 0))
        glyph = np.maximum(glyph, abs(h) - 0.53) / 9
        line = np.minimum.reduce(
            [abs(r - k) for k in (0.38, 0.68, 0.71, 0.91, 0.94, 0.983)]
        )
        star = np.minimum.reduce(
            [abs(r * cos(a + i * np.pi / 3) - 0.334) for i in range(6)]
        )
        dist = np.minimum(np.minimum(glyph, line), np.maximum(star, r - 0.68))
        if name == "Hex":
            # A blood drop inside a corona of eight recurved thorns.
            petals = abs(r - 0.49 - 0.16 * cos(8 * a + 0.6 * sin(8 * a)))
            tear = abs(r - 0.19 - 0.09 * cos(a + np.pi / 2))
            dist = np.minimum.reduce(
                [glyph, line, petals, tear, abs(r - 0.54 + 0.11 * cos(8 * a))]
            )
        alpha = np.clip(1.6 - dist * 300, 0, 1) + 0.34 * np.exp(-70 * dist)
        t = 0.48 + 0.34 * cos(6 * a) ** 4 + 0.27 * clouds
        high = (1, 0.72, 0.29) if name == "Seal" else (1, 0.09, 0.08)
        low = (0.34, 0.08, 0.65) if name == "Seal" else (0.47, 0.001, 0.01)
        glow = 0.55 + 0.38 * t
    elif name in ("Void", "Wisp"):
        low, high = (0.035, 0.009, 0.09), (0.57, 0.25, 1)
        stars = rng.random(r.shape) > 0.997
        t = 0.34 + 0.36 * clouds + 0.35 * vein + stars
        glow = np.clip(t**2 + 0.25 * vein, 0, 1)
        if name == "Wisp":
            alpha = np.clip(t + 0.22, 0, 1) * sin(np.pi * y) ** 2
    elif name == "Pulse":
        t = 0.4 + 0.28 * sin(4 * v + clouds) + 0.38 * vein + 0.18 * clouds
        glow = 0.25 + 0.68 * t**2
    dx, dy = [np.roll(t, 1, i) - np.roll(t, -1, i) for i in (1, 0)]
    scale = 0.5 / np.sqrt(1 + dx**2 + dy**2)
    color = [a + (b - a) * t for a, b in zip(low, high)]
    return [
        dds(np.stack(channels, axis=-1))
        for channels in (
            (*color, alpha),
            (0.5 + scale * dx, 0.5 + scale * dy, 0.5 + scale, alpha * 0 + 0.45),
            (glow, glow, glow, alpha * 0 + 1),
        )
    ]


def textures(folder, names):
    for name in names:
        for tag, data in zip(("", "_n", "_g"), maps(name)):
            yield f"textures/{folder}/Magic/{name}{tag}.dds", data
