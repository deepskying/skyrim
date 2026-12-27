import struct as st
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "magic-arrows/source"))
sys.path.insert(0, str(HERE.parent / "heirlooms"))
import hashlib
import inspect
import io
import math
import zipfile
from collections import defaultdict

from build import dds, p, record, records, z
from catalog import LUX, SETS
from PIL import Image, ImageDraw, ImageOps

OUT = HERE / "build"
DATA = OUT / "release" / "Atelier-1.0.0"
import bsa_reference
from nif_blocks import NifBlocks

mods = Path.home() / "Desktop/games/+skyrim/MO2/mods"
roots = {
    k: next(p for p in mods.iterdir() if p.name.startswith("服装首饰") and k in p.name)
    for k in ["BDOR Pack", "Gala - hdt", "QueenYharnam", "Luxury Collection for CBBE"]
}


def source(key):
    return roots[
        "Luxury Collection for CBBE"
        if key in LUX
        else "BDOR Pack"
        if key.startswith("BDOR")
        else "Gala - hdt"
        if key.startswith("Gala")
        else "QueenYharnam"
    ]


def nif(key):
    return next(
        source(key).glob("meshes/**/" + key + ("" if key == "ruff2" else "_1") + ".nif")
    )


def textures(data):
    i = 4
    for j in range(int.from_bytes(data[:4], "little")):
        n = int.from_bytes(data[i : i + 4], "little")
        i += 4
        yield data[i : i + n]
        i += n
    assert i == len(data)


archive = next(roots["BDOR Pack"].glob("*.bsa"))


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def diffuse(blob, tag, name):
    im = Image.open(io.BytesIO(blob)).convert("RGBA")
    im.thumbnail((2048, 2048))
    # Preserve the original opacity and material shading while applying a palette ramp.
    colors = {
        "Frost": ["#132d55", "#5788bc", "#c9dff1", "#f8fcff"],
        "Aurora": ["#0f2141", "#367686", "#a0e3e4", "#fff4ff"],
        "Raven": ["#14131d", "#352e39", "#655667", "#b7a9a0"],
        "Eclipse": ["#24141d", "#785039", "#d5b380", "#fff5df"],
    }[tag]
    if tag == "Frost" and ("foot" in name or "hand" in name or "_sho_" in name):
        colors = ["#566885", "#b0c9e2", "#ddeafa", "#ffffff"]
    if (
        tag == "Raven"
        and ("_sho_" in name or "_ub_" in name and name.endswith("_1.dds"))
        or "cloak" in name
    ):
        colors = ["#460a19", "#860c27", "#b33447", "#ecb28d"]
    if "black" in name:
        colors = ["#070609", "#18111b", "#372939", "#70595c"]
    import numpy as np

    lum = im.convert("L")
    lut = np.array([[int(c[j : j + 2], 16) for j in [1, 3, 5]] for c in colors])
    rgb = Image.merge(
        "RGB",
        [
            lum.point(np.interp(np.arange(256), [0, 75, 157, 242], col).tolist())
            for col in lut.T
        ],
    )
    if tag == "Aurora" and "12_d" in name:
        w, h = rgb.size
        y, x = np.ogrid[:h, :w]
        phase = y / h * 17 + 1.4 * np.sin(x / w * 9)
        mask = Image.fromarray((95 * (1 + np.cos(phase)) * 0.85).astype("uint8"))
        rgb = Image.composite(ImageOps.colorize(lum, "#211335", "#f0d4ff"), rgb, mask)
        d = ImageDraw.Draw(rgb, "RGBA")
        for j in range(84):
            cx, cy = (j * 877) % w, (j * j * 31 + 89) % h
            d.ellipse((cx - 2, cy - 2, cx + 2, cy + 2), fill=(255, 253, 225, 175))
    if "cloak" in name and tag == "Eclipse":
        rgb = Image.new("RGB", rgb.size, (112, 14, 37))
        w, h = rgb.size
        d = ImageDraw.Draw(rgb, "RGBA")
        cx, cy = w * 0.5, h * 0.45
        r = min(w, h) * 0.136
        gold = (255, 207, 122, 220)
        for k in range(72):
            x, y = math.cos(k * math.pi / 36), math.sin(k * math.pi / 36)
            s = 1.25 if k % 3 else 1.68
            d.line((cx + x * r, cy + y * r, cx + x * r * s, cy + y * r * s), gold, 3)
        d.ellipse((cx - r, cy - r, cx + r, cy + r), (30, 10, 22, 160), gold, 6)
        for k in range(5):
            y = cy + r * (2.05 + k * 0.53)
            d.ellipse((cx - r * 0.13, y - r * 0.13, cx + r * 0.13, y + r * 0.13), gold)
    if tag == "Aurora" and "12_d" in name:
        tint = Image.new("RGB", rgb.size)
        draw = ImageDraw.Draw(tint)
        for j in range(h):
            t = 0.5 + 0.5 * math.sin(j / h * 9)
            draw.line((0, j, w, j), (int(103 + 74 * t), int(202 - 84 * t), 220))
        from PIL import ImageChops

        rgb = ImageChops.multiply(rgb, tint)
    rgb.putalpha(im.getchannel("A"))
    return dds(rgb)


made = {}


def asset(root, tag, value, dye=False):
    if not value:
        return value
    name = value.decode().lower().replace("/", "\\").removeprefix("data\\")
    if not name.endswith((".dds", ".xml")) or name.startswith("textures\\actors\\"):
        return value
    key = (tag, name, dye)
    if key not in made:
        path = root / name
        if name == r"textures\black.dds":
            blob = dds(Image.new("RGBA", (16, 16), (0, 0, 0, 255)))
        else:
            blob = (
                path.read_bytes()
                if path.exists()
                else bsa_reference.extract(archive, name.replace("\\", "/"))
            )
        dest = name.split("\\")[0]
        dst = (
            Path(dest)
            / "Atelier"
            / tag
            / (hashlib.sha1(name.encode()).hexdigest()[:7] + "_" + Path(name).name)
        )
        if name.endswith(".xml"):
            ET.fromstring(blob)
        elif dye and not tag.startswith("Lux"):
            # Cache by source and generator, outside the packaged tree.
            cache = (
                OUT
                / "cache"
                / (
                    hashlib.sha256(
                        blob
                        + tag.encode()
                        + name.encode()
                        + inspect.getsource(diffuse).encode()
                    ).hexdigest()
                    + ".dds"
                )
            )
            if not cache.exists():
                write(cache, diffuse(blob, tag, name))
            blob = cache.read_bytes()
        write(DATA / dst, blob)
        made[key] = str(dst).encode()
    return made[key]


def mesh(src, dst, tag, key, slot):
    n = NifBlocks(src)
    fitted = False
    root = source(key)
    n.strings = [
        asset(root, tag, x) if x.lower().endswith(b".xml") else x for x in n.strings
    ]
    for i, (t, d) in enumerate(n.blocks):
        if t == "NiSkinPartition" and key == "BDOR_Valoren_Cape" and not fitted:
            # Ease the mantle over the bell skirt without changing its rig or vertex order.
            import numpy as np

            d = bytearray(d)
            _, size, stride = st.unpack_from("<III", d)
            v = np.ndarray(
                (size // stride, 3), "<f4", buffer=d, offset=20, strides=(stride, 4)
            )
            if v[:, 2].min() < 55 and v[:, 2].max() > 108 and v[:, 1].max() < 0:
                amount = np.clip((95 - v[:, 2]) / 46, 0, 1)
                v[:, 1] -= amount * 38
                v[:, 0] *= 1 + 0.27 * amount
                uv = np.ndarray(
                    (size // stride, 2), "<f2", buffer=d, offset=36, strides=(stride, 2)
                )
                uv[:, 0] = 0.5 + v[:, 0] / 80
                uv[:, 1] = (115 - v[:, 2]) / 72
                fitted = True
            d = bytes(d)
        if t == "BSShaderTextureSet":
            parts = [asset(root, tag, x, j == 0) for j, x in enumerate(textures(d))]
            d = p(len(parts)) + b"".join(p(len(x)) + x for x in parts)
        elif t == "NiSkinInstance" and slot != 32:
            # Plain skins lack a body-part table. Keep each existing partition
            # with its original bone list, just assign the item's explicit slot.
            kind, partitions = n.blocks[int.from_bytes(d[4:8], "little")]
            assert kind == "NiSkinPartition"
            count = int.from_bytes(partitions[:4], "little")
            assert count and len(d) == 16 + 4 * int.from_bytes(d[12:16], "little")
            t = "BSDismemberSkinInstance"
            d += p(count) + st.pack("<HH", 0x101, slot) * count
        elif t == "BSDismemberSkinInstance" and slot != 32:
            # Separate boots, gloves and capes must not claim the torso partition.
            offset = 16 + 4 * int.from_bytes(d[12:16], "little")
            count = int.from_bytes(d[offset : offset + 4], "little")
            assert len(d) == offset + 4 + 4 * count
            d = d[: offset + 4] + b"".join(
                d[j : j + 2] + st.pack("<H", slot) for j in range(offset + 4, len(d), 4)
            )
        n.blocks[i] = (t, d)
    dst.parent.mkdir(parents=True, exist_ok=True)
    n.save(dst)


def assets():
    for tag, _, items in SETS:
        for key, _, slot in items:
            print(key, flush=True)
            src = nif(key)
            for path in (
                [src, src.with_name(key + "_0.nif")] if key != "ruff2" else [src]
            ):
                mesh(path, DATA / "meshes/Atelier" / tag / path.name, tag, key, slot)
    for key, (tag, title) in LUX.items():
        src = nif(key)
        for path in [src, src.with_name(key + "_0.nif")]:
            mesh(path, DATA / "meshes/Atelier/Lux" / path.name, tag, key, 37)


def sliders():
    slides = DATA / "CalienteTools/BodySlide"
    info = ET.Element("SliderSetInfo", version="1")
    projects = defaultdict(list)
    for r in roots.values():
        for osp in r.rglob("*.osp"):
            for entry in ET.parse(osp).iter("SliderSet"):
                projects[entry.findtext("OutputFile", "").lower()].append((osp, entry))
    for tag, folder, key, slot in pieces():
        if key == "ruff2":
            continue
        choices = projects[key.lower()]
        osp, entry = max(
            choices,
            key=lambda x: (
                "[SMP]" in x[1].get("name"),
                "3BA" in x[1].get("name"),
                x[0].name == "Luxury Collection.osp",
            ),
        )
        src = (
            source(key)
            / "CalienteTools/BodySlide/ShapeData"
            / entry.findtext("DataFolder")
        )
        label = "Atelier " + tag + " " + key
        target = slides / "ShapeData" / label
        entry.set("name", label)
        entry.find("OutputPath").text = str(Path("meshes/Atelier") / folder)
        entry.find("OutputFile").text = key
        entry.find("DataFolder").text = label
        for shape in entry.iter("Shape"):
            if shape.get("DataFolder") not in (None, "CBBE"):
                shape.set("DataFolder", label)
        for data in entry.iter("Data"):
            if data.get("local") == "true":
                osd = data.text.split("\\")[0]
                if not (target / osd).exists():
                    write(target / osd, (src / osd).read_bytes())
        base = entry.findtext("SourceFile")
        mesh(src / base, target / base, tag, key, slot)
        info.append(entry)
    assert len(info) == 15
    write(
        slides / "SliderSets/Atelier.osp",
        ET.tostring(info, encoding="utf-8", xml_declaration=True),
    )


def pieces():
    for tag, _, items in SETS:
        for key, _, slot in items:
            yield tag, tag, key, slot
    for key, (tag, _) in LUX.items():
        yield tag, "Lux", key, 37


LOCAL = 0x02000000
HEIRLOOM = LOCAL + 0x800


def plugin():
    groups = defaultdict(list)

    def add(t, i, fields):
        groups[t].append(record(t, LOCAL + i, fields))

    add(b"KYWD", 0x800, [(b"EDID", z("AtelierHeirloom"))])
    # Vanilla humans, elves, their vampire counterparts and Serana's cured race.
    races = [
        0x13741,
        0x13742,
        0x13743,
        0x13744,
        0x13746,
        0x13747,
        0x13748,
        0x13749,
        0x8883C,
        0x8883D,
        0x88840,
        0x88844,
        0x88794,
        0xA82B9,
        0x88846,
        0x88884,
        0x0100E88A,
    ]

    def garment(i, group, key, title, slot):
        ed = "Atelier" + group + str(i)
        path = z(str(Path("Atelier") / group / nif(key).name))
        armor = group in ("Frost", "Raven") and slot in (32, 33, 37)
        mask = p(1 << (slot - 30))
        keywords = (
            [0x6BBD3, 0x6BBDB, 0x8F959, {32: 0x6C0EC, 33: 0x6C0EF, 37: 0x6C0ED}[slot]]
            if armor
            else [
                0x6BBE8,
                0x8F95B,
                {32: 0xA8657, 34: 0x10CD13, 37: 0x10CD12, 35: 0x10CD0A}.get(
                    slot, 0x10CD13
                ),
            ]
        )
        if slot == 46:
            keywords.pop()
        keywords.append(HEIRLOOM)
        priority = 5 if slot == 32 else 10
        dnam = st.pack(
            "<8Bf", 5, priority, 0, 2 if key != "ruff2" else 0, 0, 0, 0, 23, 0.5
        )
        aa = [
            (b"EDID", z(ed + "AA")),
            (b"BOD2", mask + p(2)),
            (b"RNAM", p(0x19)),
            (b"DNAM", dnam),
            (b"MOD3", path),
        ]
        if slot in (33, 34):
            aa.append((b"MOD5", path))
        aa.extend((b"MODL", p(r)) for r in races)
        add(b"ARMA", i + 0x100, aa)
        rating = {32: 28, 33: 9, 37: 9}.get(slot, 0) if armor else 0
        add(
            b"ARMO",
            i,
            [
                (b"EDID", z(ed)),
                (b"OBND", st.pack("<6h", -15, -12, -10, 15, 12, 10)),
                (b"FULL", z(title)),
                (b"MOD4", path),
                (b"BOD2", mask + p(0 if armor else 2)),
                (b"RNAM", p(0x19)),
                (b"KSIZ", p(len(keywords))),
                (b"KWDA", b"".join(map(p, keywords))),
                (b"DESC", z("绮装阁 · 专属装备")),
                (b"MODL", p(LOCAL + i + 0x100)),
                (
                    b"DATA",
                    st.pack(
                        "<If", 800 if slot == 32 else 300, 3.0 if slot == 32 else 1.0
                    ),
                ),
                (b"DNAM", p(100 * rating)),
            ],
        )
        add(
            b"COBJ",
            i + 0x200,
            [
                (b"EDID", z(ed + "Forge")),
                (b"COCT", p(2)),
                (b"CNTO", p(0xDB5D2) + p(3 if slot == 32 else 1)),
                (b"CNTO", p(0x800E4) + p(2)),
                (b"CNAM", p(LOCAL + i)),
                (b"BNAM", p(0x88105)),
                (b"NAM1", b"\x01\0"),
            ],
        )

    for j, (tag, name, items) in enumerate(SETS):
        start = 0x810 + j * 16
        for k, (key, title, slot) in enumerate(items):
            garment(start + k, tag, key, name + " · " + title, slot)
        add(
            b"OTFT",
            0xB00 + j,
            [
                (b"EDID", z("Atelier" + tag + "Outfit")),
                (b"INAM", b"".join(p(LOCAL + start + k) for k in range(len(items)))),
            ],
        )
    for key, (tag, title) in LUX.items():
        garment(0x850 + int(tag[-2:]), "Lux", key, "绮装阁 · " + title, 37)
    header = [
        (
            b"HEDR",
            st.pack("<fII", 1.7, sum(len(g) + 1 for g in groups.values()), 0xB04),
        ),
        (b"CNAM", z("Atelier")),
    ]
    for master in ["Skyrim.esm", "Dawnguard.esm"]:
        header.extend([(b"MAST", z(master)), (b"DATA", bytes(8))])
    blob = record(b"TES4", 0, header, 0x200)
    for t in [b"KYWD", b"ARMO", b"COBJ", b"ARMA", b"OTFT"]:
        body = b"".join(groups[t])
        blob += b"GRUP" + p(len(body) + 24) + t + bytes(12) + body
    write(DATA / "Atelier.esp", blob)


def verify():
    items = list(records((DATA / "Atelier.esp").read_bytes()))
    table = {i: (t, dict(a)) for t, i, f, a in items}
    assert len(items) == len(table) == 54
    assert [v for k, v in items[0][3] if k == b"MAST"] == [
        z("Skyrim.esm"),
        z("Dawnguard.esm"),
    ]
    assert items[0][2] & 0x200 and table[HEIRLOOM][1][b"EDID"] == z("AtelierHeirloom")
    for i, (t, a) in table.items():
        if t == b"ARMO":
            assert a[b"KWDA"].endswith(p(HEIRLOOM))
            assert table[i + 0x200][1][b"CNAM"] == p(i)
            assert a[b"MODL"] == p(i + 0x100)
            aa = table[i + 0x100][1]
            assert aa[b"BOD2"][:4] == a[b"BOD2"][:4]
            model = DATA / "meshes" / aa[b"MOD3"][:-1].decode()
            assert model.is_file()
            slot = 29 + int.from_bytes(a[b"BOD2"][:4], "little").bit_length()
            if slot != 32:
                for kind, data in NifBlocks(model).blocks:
                    assert kind != "NiSkinInstance"
                    if kind == "BSDismemberSkinInstance":
                        start = 20 + 4 * int.from_bytes(data[12:16], "little")
                        assert all(
                            part == slot
                            for _, part in st.iter_unpack("<HH", data[start:])
                        )
            if model.stem.endswith("_1"):
                assert model.with_name(model.stem[:-1] + "0.nif").exists()
        if t == b"OTFT":
            masks = [
                table[j][1][b"BOD2"][:4] for (j,) in st.iter_unpack("<I", a[b"INAM"])
            ]
            assert len(masks) == len(set(masks))
    for path in DATA.rglob("*.nif"):
        n = NifBlocks(path)
        for v in n.strings:
            if v.lower().endswith(b".xml"):
                assert (DATA / v.decode()).is_file(), v
        for t, d in n.blocks:
            if t == "BSShaderTextureSet":
                for v in textures(d):
                    if v and not v.lower().startswith(b"textures\\actors\\"):
                        assert (DATA / v.decode()).is_file(), v
    for key, (tag, title) in LUX.items():
        for w in [0, 1]:
            path = DATA / "meshes/Atelier/Lux" / (key + "_" + str(w) + ".nif")
            original = NifBlocks(nif(key).with_name(path.name))
            final = NifBlocks(path)
            assert final.strings == original.strings and any(
                b"pos" in v for v in final.strings
            )
            assert [d for t, d in final.blocks if t == "NiSkinPartition"] == [
                d for t, d in original.blocks if t == "NiSkinPartition"
            ]
    slides = DATA / "CalienteTools/BodySlide"
    for entry in ET.parse(slides / "SliderSets/Atelier.osp").iter("SliderSet"):
        src = slides / "ShapeData" / entry.findtext("DataFolder")
        assert (src / entry.findtext("SourceFile")).is_file()
        assert (
            DATA
            / entry.findtext("OutputPath")
            / (entry.findtext("OutputFile") + "_1.nif")
        ).is_file()
        for node in entry.iter("Data"):
            if node.get("local") == "true":
                assert (src / node.text.split("\\")[0]).is_file()
    assert len(list((DATA / "meshes").rglob("*.nif"))) == 31
    print(
        "Verified 16 garments, 4 outfits, 16 recipes and asset references.", flush=True
    )


def pack():
    verify()
    for name, optional in [("Atelier-1.0.0", False), ("Atelier-BodySlide-1.0.0", True)]:
        with zipfile.ZipFile(
            OUT / (name + ".zip"), "w", zipfile.ZIP_DEFLATED, compresslevel=2
        ) as arc:
            for file in sorted(DATA.rglob("*")):
                if file.is_file() and ("CalienteTools" in file.parts) == optional:
                    arc.write(file, file.relative_to(DATA))
        with zipfile.ZipFile(OUT / (name + ".zip")) as arc:
            assert arc.testzip() is None
    dll = (
        HERE.parent / "workshop/native/build/windows/x64/release/EquipmentWorkshop.dll"
    )
    assert b"AtelierHeirloom" in dll.read_bytes()
    with zipfile.ZipFile(
        OUT / "Atelier-Workshop-2.17.2.zip", "w", zipfile.ZIP_DEFLATED
    ) as arc:
        arc.write(dll, "SKSE/Plugins/EquipmentWorkshop.dll")
        web = HERE.parent / "durability-manager/web/dist"
        for ui in ["MeridianUI/equipmentworkshop", "PrismaUI/views/DurabilityManager"]:
            arc.write(web / "index.html", ui + "/index.html")
            for file in (web / "assets").iterdir():
                if file.suffix == ".js":
                    assert b"heirloom" in file.read_bytes()
                arc.write(file, ui + "/assets/" + file.name)


if __name__ == "__main__":
    assets()
    sliders()
    plugin()
    pack()
