"""Build private Skyrim SE outfit addons from the two installed companion mods."""

import io
import math
import re
import struct as st
import sys
import zipfile
import zlib
from collections import defaultdict
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

BASE = Path.home() / "Desktop/games/+skyrim/MO2/mods"


def records(data):
    i = 0
    while i < len(data):
        t, n, flags, id = st.unpack_from("<4sIII", data, i)
        if t == b"GRUP":
            yield from records(data[i + 24 : i + n])
            i += n
            continue
        b = data[i + 24 : i + 24 + n]
        i += 24 + n
        if flags & 0x40000:
            b = zlib.decompress(b[4:])
        if t not in [b"TES4", b"ARMO", b"ARMA", b"OTFT", b"KYWD", b"COBJ"]:
            continue
        fields = []
        j = 0
        while j < len(b):
            k, m = st.unpack_from("<4sH", b, j)
            j += 6
            fields.append((k, b[j : j + m]))
            j += m
        yield t, id, flags & ~0x40000, fields


OUT = Path(__file__).parent / "build"
LOCAL = 0x5000000
PARENT = 0x4000000


def p(i):
    return st.pack("<I", i)


def z(s):
    return s.encode() + b"\0"


def record(t, id, fields, flags=0):
    data = b"".join(k + st.pack("<H", len(v)) + v for k, v in fields)
    return st.pack("<4sIIIIHH", t, len(data), flags, id, 0, 44, 0) + data


def dds(im):
    # Write a full BGRA8 mip chain, keeping the transparent embroidery edges.
    buf = io.BytesIO()
    im.save(buf, format="DDS")
    data = bytearray(buf.getvalue())
    levels = 1
    while max(im.size) > 1:
        im = im.resize(tuple(max(1, n // 2) for n in im.size), Image.Resampling.LANCZOS)
        data.extend(im.tobytes("raw", "BGRA"))
        levels += 1
    data[8:12] = p(0x2100F)
    data[28:32] = p(levels)
    data[108:112] = p(0x401008)
    return data


def embroidery(size, style):
    tile = Image.new("L", (256, 256))
    d = ImageDraw.Draw(tile)

    def line(pts, w=3):
        d.line(pts, 255, width=w, joint="curve")

    for x, y in [(64, 64), (192, 192)]:
        if style in ["is", "iw"]:
            for k in range(6 if style == "is" else 4):
                a = k * math.pi / (3 if style == "is" else 2)

                def pt(u, v):
                    return (
                        x + u * math.cos(a) - v * math.sin(a),
                        y + u * math.sin(a) + v * math.cos(a),
                    )

                line([pt(0, 0), pt(49, 0)], 4)
                for h in [16, 30]:
                    line([pt(h + 10, -10), pt(h, 0), pt(h + 10, 10)])
        elif style == "sr":
            for j in range(3):
                for k in range(5):
                    a = k * 2 * math.pi / 5 + j * 0.65
                    line(
                        [
                            (
                                x
                                + (13 + j * 13 + 7 * math.cos(t * 2.5))
                                * math.cos(a + t),
                                y
                                + (13 + j * 13 + 7 * math.cos(t * 2.5))
                                * math.sin(a + t),
                            )
                            for t in np.linspace(-0.65, 0.65, 25)
                        ],
                        4,
                    )
            line(
                [(x - 38, y + 14), (x - 53, y - 8), (x - 54, y + 23), (x - 26, y + 32)]
            )
        else:
            for s in [-1, 1]:
                line(
                    [
                        (x, y + 4),
                        (x + s * 19, y - 20),
                        (x + s * 55, y - 32),
                        (x + s * 38, y + 2),
                        (x + s * 8, y + 12),
                        (x + s * 23, y + 26),
                        (x + s * 13, y + 38),
                        (x, y + 5),
                    ]
                )
                line([(x, y + 4), (x + s * 55, y - 32)], 2)
    for x, y in [(64, 192), (192, 64)]:
        line([(x, y - 9), (x + 6, y), (x, y + 9), (x - 6, y), (x, y - 9)], 2)
    mask = Image.new("L", size)
    for x in range(0, size[0], 256):
        for y in range(0, size[1], 256):
            mask.paste(tile, (x, y))
    return mask


def dye(im, style, stem):
    r, g, b = [np.asarray(c, dtype=np.float32) for c in im.split()[:3]]
    lum = (r * 0.3 + g * 0.55 + b * 0.15) / 255
    if style in ("is", "iw"):
        # The source gradient runs from coral at the waist to cyan at the train.
        mix = np.clip((b - r + 35) / 180, 0, 1)
        sky = style == "is"
        top, hem = (
            ((211, 232, 249), (73, 157, 231)) if sky else ((21, 34, 72), (43, 109, 152))
        )
        metal = (214, 234, 251)
        trim = (np.maximum.reduce([r, g, b]) - np.minimum.reduce([r, g, b]) < 39) & (
            lum < 0.66
        )
        gem = np.clip((r - b - 54) / 36, 0, 1) * np.clip((64 - g) / 32, 0, 1)
        cloth = [
            (a * (1 - mix) + c * mix) * (0.26 + lum * 1.06) for a, c in zip(top, hem)
        ]
        cloth = [
            gem * v * lum * 2.7 + (1 - gem) * c for v, c in zip((57, 218, 255), cloth)
        ]
    else:
        rose = style == "sr"
        metal = (242, 183, 98)
        trim = (
            ((r > b + 15) & (g > b + 8)) if not rose else ((b > r + 19) & (b > g + 14))
        )
        dark = (24, 16, 29)
        wine = (187, 17, 43) if rose else (130, 15, 44)
        mix = (
            np.clip((r - g - 6) / 40, 0, 1)
            if rose
            else np.clip((r - b + 27) / 36, 0, 1)
        )
        if "355a" in stem:
            mix *= 0.46
        if "355g" in stem:
            mix = 1
        cloth = [
            (a * (1 - mix) + c * mix) * (0.19 + lum**2 * 1.28) + lum**6 * 30
            for a, c in zip(dark, wine)
        ]
    pattern = np.asarray(embroidery(im.size, style), dtype=np.float32) / 255
    pattern *= 0.59 if style == "is" else 0.32
    out = Image.merge(
        "RGBA",
        [
            Image.fromarray(
                np.clip(
                    np.where(
                        trim, m * (0.19 + lum * 1.48), c * (1 - pattern) + pattern * m
                    ),
                    0,
                    255,
                ).astype("uint8")
            )
            for c, m in zip(cloth, metal)
        ]
        + [im.getchannel("A")],
    )
    assert out.getchannel("A").tobytes() == im.getchannel("A").tobytes()
    return out


def model(root, folder, modelpath, style, generated):
    data = (root / "meshes" / modelpath).read_bytes()
    # Equal-length replacements leave every NIF block offset and SMP binding intact.
    for old in set(re.findall(rb"textures\\[A-Za-z0-9\\]+\\qt[0-9a-z]+\.dds", data)):
        new = old.replace(b"\\qt", b"\\" + style.encode())
        dst = folder / new.decode()
        if dst not in generated:
            generated.add(dst)
            source = root / old.decode()
            cache = (
                Path(sys.argv[2]) / source.with_suffix(".png").name
                if len(sys.argv) > 2
                else source
            )
            im = Image.open(cache).convert("RGBA")
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(dds(dye(im, style, source.stem)))
            assert (
                Image.open(dst).getchannel("A").tobytes()
                == im.getchannel("A").tobytes()
            )
        data = data.replace(old, new)
    assert b"\\" + style.encode() in data
    target = modelpath.replace("\\qt", "\\" + style)
    dst = folder / "meshes" / target
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_bytes(data)
    return target


def build(prefix, parent, sets):
    root = next(BASE.glob("*-" + parent))
    plugin = parent + ".esp"
    original = {i: (t, f, a) for t, i, f, a in records((root / plugin).read_bytes())}
    masters = [v for k, v in original[0][2] if k == b"MAST"]
    assert len(masters) == 4 and masters[-1] == z("CompanionCore.esm")
    title = prefix + "Heirlooms"
    folder = OUT / (title + "-1.0.1")
    folder.mkdir(parents=True, exist_ok=True)
    generated = set()
    groups = defaultdict(list)

    def add(t, id, a, flags=0):
        groups[t].append(record(t, LOCAL + id, a, flags))

    add(b"KYWD", 0x800, [(b"EDID", z(prefix + "Heirloom"))])
    for j, (style, name, old, otft, accessory) in enumerate(sets):
        start = 0x810 + j * 16
        for n in range(2):
            armo = original[PARENT + old + n]
            arma = original[int.from_bytes(dict(armo[2])[b"MODL"], "little")]
            modelpath = dict(arma[2])[b"MOD3"][:-1].decode()
            newpath = model(root, folder, modelpath, style, generated)
            for offset, (t, flags, a) in [(0, armo), (2, arma)]:
                fields = []
                for k, v in a:
                    if k == b"EDID":
                        v = z(f"{prefix}{style}{t.decode()}{n}")
                    elif k == b"FULL":
                        v = z(name + (" · " + accessory if n else ""))
                    elif k in (b"MOD3", b"MOD4", b"MOD5") and v.lower().endswith(
                        b".nif\0"
                    ):
                        assert v == z(modelpath)
                        v = z(newpath)
                    elif k == b"MODL" and t == b"ARMO":
                        v = p(LOCAL + start + n + 2)
                    elif k == b"KSIZ":
                        v = p(int.from_bytes(v, "little") + 1)
                    elif k == b"KWDA":
                        v += p(LOCAL + 0x800)
                    fields.append((k, v))
                add(t, start + n + offset, fields, flags)
            add(
                b"COBJ",
                start + 5 + n,
                [
                    (b"EDID", z(f"{prefix}{style}Forge{n}")),
                    (b"COCT", p(2)),
                    (b"CNTO", p(0xDB5D2) + p(1 if n else 3)),
                    (b"CNTO", p(0x800E4) + p(2)),
                    (b"CNAM", p(LOCAL + start + n)),
                    (b"BNAM", p(0x88105)),
                    (b"NAM1", b"\x01\0"),
                ],
            )
        items = dict(original[PARENT + otft][2])[b"INAM"]
        assert items.startswith(p(PARENT + old) + p(PARENT + old + 1))
        add(
            b"OTFT",
            start + 4,
            [
                (b"EDID", z(prefix + style + "Outfit")),
                (b"INAM", p(LOCAL + start) + p(LOCAL + start + 1) + items[8:]),
            ],
        )
    header = [
        (
            b"HEDR",
            st.pack("<fII", 1.7, sum(len(g) + 1 for g in groups.values()), 0x827),
        ),
        (b"CNAM", z("Heirlooms")),
    ]
    for m in masters + [z(plugin)]:
        header.extend([(b"MAST", m), (b"DATA", bytes(8))])
    blob = record(b"TES4", 0, header, 0x200)
    for t in [b"KYWD", b"ARMO", b"COBJ", b"ARMA", b"OTFT"]:
        body = b"".join(groups[t])
        blob += b"GRUP" + p(len(body) + 24) + t + bytes(12) + body
    (folder / (title + ".esp")).write_bytes(blob)
    table = {i: (t, dict(a)) for t, i, f, a in records(blob)}
    assert len(table) == 16
    for i, (t, a) in table.items():
        if t == b"ARMO":
            assert a[b"KWDA"].endswith(p(LOCAL + 0x800)) and len(
                a[b"KWDA"]
            ) == 4 * int.from_bytes(a[b"KSIZ"], "little")
            aa = table[int.from_bytes(a[b"MODL"], "little")][1]
            assert (folder / "meshes" / aa[b"MOD3"][:-1].decode()).exists()
        if t == b"COBJ":
            assert table[int.from_bytes(a[b"CNAM"], "little")][0] == b"ARMO"
    with zipfile.ZipFile(
        Path(str(folder) + ".zip"), "w", zipfile.ZIP_DEFLATED, compresslevel=3
    ) as archive:
        for path in folder.rglob("*"):
            if path.is_file():
                archive.write(path, path.relative_to(folder))
    print(folder, flush=True)


if __name__ == "__main__":
    if len(sys.argv) > 1:
        BASE = Path(sys.argv[1])
    build(
        "BS",
        "Ice",
        [
            ("is", "霜华圣歌", 0x900, 0x86D, "流霜袖"),
            ("iw", "凛冬行者", 0x900, 0x86D, "冬夜袖"),
        ],
    )
    build(
        "SN",
        "SeranaNocturne",
        [
            ("sn", "绯夜咏叹", 0x820, 0x850, "蝶翼披肩"),
            ("sr", "荆棘女王", 0x824, 0x851, "荆棘袖"),
        ],
    )
