"""Build the optional private Serana hair wardrobe from local RaceMenu presets."""

from collections import defaultdict
import json
from pathlib import Path
import struct as st
import subprocess
from zipfile import ZipFile, ZIP_DEFLATED
import xml.etree.ElementTree as ET
from appearance import (
    MO,
    PROFILE,
    GAME,
    LOCAL,
    fields,
    records,
    record,
    p,
    u,
    z,
    sub,
    nif,
    NORD,
    CURED,
)
from build import MASTERS, group
from hair_mesh import parse, combine, SHAPES

VERSION = "1.0.0"
NAME = "SNHairWardrobe"
ROOT = Path(__file__).resolve().parents[1]
DINT = {333: "Titanium", 367: "Anchor", 519: "Dreamgirl", 596: "Hello"}
YUN = {369: "Angel", 398: "bella"}
KS = {468: "Cliche", 560: "FoamSummer", 572: "Gecko", 623: "Jackdaw"}
PREFIX = "serananocturne\\wardrobe\\"
SLOTS = (
    62,
    117,
    243,
    284,
    325,
    333,
    348,
    367,
    369,
    388,
    398,
    450,
    459,
    460,
    468,
    478,
    488,
    519,
    522,
    560,
    572,
    578,
    596,
    599,
    620,
    623,
    692,
)
DIRS = [MO / "overwrite"] + [
    MO / "mods" / x[1:]
    for x in (PROFILE / "modlist.txt").read_text("utf-8-sig").splitlines()
    if x.startswith("+") and not x.endswith(NAME)
]


def read(k):
    assert not Path(k).is_absolute() and ".." not in Path(k).parts
    for d in DIRS:
        if (d / k).is_file():
            return (d / k).read_bytes()
    if k.startswith("textures\\sghairs\\"):
        import sys

        sys.path.insert(0, str(ROOT.parent / "arcane-arsenal/source"))
        import bsa_reference

        archive = next(
            d / "SGHairPackBase - Textures.bsa"
            for d in DIRS
            if (d / "SGHairPackBase - Textures.bsa").is_file()
        )
        return bsa_reference.extract(archive, k.replace("\\", "/"))
    raise FileNotFoundError(k)


def table(name):
    return {
        j & 0xFFFFFF: list(fields(b))
        for t, j, _, b in records(read(name))
        if t == "HDPT"
    }


def path(row):
    return dict(row)["MODL"][:-1].decode()


class Serana:
    name = NAME
    root = ROOT
    slots = SLOTS
    dint = DINT
    ks = KS
    yun = YUN
    namespace = PREFIX
    editor = "SNHair"
    preset = "serana"
    primary = 0x19
    races = (NORD, CURED)
    masters = MASTERS
    scripts = ROOT / "source"


def load(config=Serana):
    tables = {name: table(name) for name in ("SGHairPackAIO.esp", "KS Hairdo's.esp")}
    sg = table("SGHairPackBase.esm")
    ks = table("KSHairdosSMP.esp")
    folder = MO / "overwrite/SKSE/Plugins/CharGen/Presets"
    for n in config.slots:
        slot = json.loads(
            (folder / f"{config.preset}-{n}.jslot").read_text("utf-8-sig")
        )
        (key,) = [
            a["formIdentifier"]
            for a in slot["headParts"]
            if a["formIdentifier"].split("|")[0] in tables
        ]
        plugin, code = key.split("|")
        rows = tables[plugin]
        row = rows[int(code, 16)]
        assert u(dict(row)["PNAM"]) == 3
        title = Path(path(row)).stem
        if plugin.startswith("SG"):
            title = title.removeprefix("hair")
        match = {**config.dint, **config.yun, **config.ks}.get(n)
        if match:
            assert title.lower().replace(" ", "") == match.lower().replace(" ", "")
        if n in config.dint:
            files = [
                f"KS Hairdo's\\HDT_dint999\\wig\\{match}.nif",
                "KS Hairdo's\\HDT_dint999\\wig\\_CollisionBodyX_1.nif",
            ]
        elif n in config.yun:
            files = [f"YunDao_Hdt\\Hair\\{match}.nif"]
        else:
            if n in config.ks:
                rows = ks
                (row,) = [
                    v
                    for v in rows.values()
                    if dict(v)["EDID"].lower() == z("kssmp_" + match.lower())
                ]
            files = [path(row)]
            for k, v in row:
                if k == "HNAM":
                    parent = sg if plugin.startswith("SG") and u(v) >> 24 == 1 else rows
                    files.append(path(parent[u(v) & 0xFFFFFF]))
        yield n, title, key, files


def model(n, files, assets, config=Serana):
    meshes = [parse(read("meshes/" + file)) for file in files]
    collision = None
    if n in config.dint:
        # The original two-slot wig puts the body collider on 41. Fold the
        # collider and its XML into the main rig to leave slot 41 available.
        extra = meshes[1]
        assert u(extra.blocks[0], 4) == 1 and extra.types[1] == b"NiStringExtraData"
        collision = read(extra.names[u(extra.blocks[1], 4)].decode())
        extra.blocks[0] = extra.blocks[0][:4] + p(0) + extra.blocks[0][12:]
        extra.names[u(extra.blocks[1], 4)] = b"SNMergedBody"
    expected = sum(t in SHAPES for m in meshes for t in m.types)
    data = meshes[0].encode() if n in config.yun else combine(meshes)
    configs = []

    def rewrite(v):
        value = v.decode("latin1").lower().replace("/", "\\").removeprefix("data\\")
        if not value.endswith((".dds", ".xml")):
            return v
        root = "textures" if value.endswith(".dds") else "meshes"
        rel = value.removeprefix(root + "\\")
        key = root + "\\" + config.namespace + rel
        source = read(root + "\\" + rel)
        if root == "textures":
            assert source.startswith(b"DDS ")
        else:
            if collision:
                ET.fromstring(collision)
                start = collision.index(b">", collision.index(b"<system")) + 1
                source = source.replace(
                    b"</system>",
                    collision[start : collision.rindex(b"</system>")] + b"</system>",
                )
            mesh_names = set(parse(data).names)
            if n == 519:
                for side in (b"LL", b"RR"):
                    prefix = b"KS_Dreamgirl_" + side
                    assert prefix + b" 1" in mesh_names
                    source = source.replace(prefix + b"0 ", prefix + b" ")
            xml = ET.fromstring(source)
            if n in (150, 369, 398, 468, 623):
                # The source XML also covers longer rigs and elven variants.
                # Keep external skeleton nodes, cut only absent style-specific links.
                for parent in list(xml.iter()):
                    for node in list(parent):
                        keys = (
                            ("name",)
                            if node.tag == "bone"
                            or node.tag in ("per-triangle-shape", "per-vertex-shape")
                            else ("bodyA", "bodyB", "bone")
                        )
                        if any(
                            v.startswith(("dd", "xx", "Jackdaw ", "KSSMP_"))
                            and v.encode() not in mesh_names
                            for v in (node.get(k, "") for k in keys)
                        ):
                            parent.remove(node)
                source = ET.tostring(xml, encoding="utf-8", xml_declaration=True)
            for node in xml.iter():
                keys = ("name",) if node.tag == "bone" else ("bodyA", "bodyB", "bone")
                for attr in keys:
                    v = node.get(attr)
                    assert not v or v.startswith("NPC") or v.encode() in mesh_names, (
                        n,
                        v,
                    )
            assert xml.tag == "system" and xml.findall("bone")
            configs.append(xml)
        assert assets.setdefault(key, source) == source
        return key.encode()

    result = nif(data, rewrite)
    m = parse(result)
    assert sum(t in SHAPES for t in m.types) == expected
    assert len(configs) == int(n in config.dint or n in config.ks or n in config.yun)
    if configs:
        assert b"HDT Skinned Mesh Physics Object" in result
        if collision:
            assert b"collision body" in m.names
    for i, (t, b) in enumerate(zip(m.types, m.blocks)):
        if t in SHAPES:
            off = 76 if t == b"NiTriShape" else 88
            assert m.types[u(b, off)] in (b"NiSkinInstance", b"BSDismemberSkinInstance")
    return result


def plugin(assets, config=Serana):
    groups = defaultdict(list)

    def add(kind, ident, body, flags=0):
        groups[kind].append(record(kind, LOCAL + ident, flags, body))

    def ed(name):
        return sub("EDID", z(name))

    body = sub("BOD2", p(2) + p(2)) + sub("RNAM", p(config.primary))
    script = config.name.encode()
    vmad = st.pack("<4H", 5, 2, 1, len(script)) + script + bytes(3)
    add(
        "QUST",
        0x800,
        ed(config.editor + "Manager")
        + sub("VMAD", vmad)
        + sub("DNAM", st.pack("<HBBII", 0x11, 10, 0, 0, 0))
        + sub("NEXT", b"")
        + sub("ANAM", p(0)),
    )
    add(
        "GLOB",
        0x801,
        ed(config.editor + "Style")
        + sub("FNAM", b"f")
        + sub("FLTV", st.pack("<f", -1.0)),
    )
    add(
        "FLST",
        0x802,
        ed(config.editor + "Choices")
        + b"".join(sub("LNAM", p(LOCAL + 0x900 + n)) for n in config.slots),
    )
    manifest = []
    for n, title, key, files in load(config):
        name = config.namespace + str(n) + ".nif"
        assets["meshes\\" + name] = model(n, files, assets, config)
        addon = (
            ed(f"{config.editor}Model{n}")
            + body
            + sub("DNAM", bytes([10, 10]) + bytes(10))
            + sub("MOD3", z(name))
            + b"".join(sub("MODL", p(r)) for r in config.races)
        )
        add("ARMA", 0xC00 + n, addon)
        armor = (
            ed(f"{config.editor}{n}")
            + sub("OBND", bytes(12))
            + sub("FULL", z(title))
            + body
            + sub("DESC", b"\0")
            + sub("MODL", p(LOCAL + 0xC00 + n))
            + sub("DATA", bytes(8))
            + sub("DNAM", p(0))
        )
        add("ARMO", 0x900 + n, armor, 4)
        mode = (
            "SMP" if n in config.dint or n in config.yun or n in config.ks else "Static"
        )
        manifest.append(f"{n}\t{title}\t{mode}\t{key}\t{files[0]}")
    assert len(set(x.split("\t")[3] for x in manifest)) == len(config.slots)
    header = sub("HEDR", st.pack("<fII", 1.7, 8 + 2 * len(config.slots), 0xF00)) + sub(
        "CNAM", z(config.name)
    )
    for master in config.masters:
        header += sub("MAST", z(master)) + sub("DATA", bytes(8))
    plugin = record("TES4", 0, 0x200, header) + b"".join(
        group(t.encode(), 0, b"".join(groups[t]))
        for t in ("GLOB", "ARMO", "QUST", "ARMA", "FLST")
    )
    rows = {j: (t, f, dict(fields(b))) for t, j, f, b in records(plugin)}
    for n in config.slots:
        t, f, r = rows[LOCAL + 0x900 + n]
        assert (t, f) == ("ARMO", 4) and u(r["BOD2"]) == 2
        typ, _, addon = rows[u(r["MODL"])]
        assert typ == "ARMA" and "meshes\\" + addon["MOD3"][:-1].decode() in assets
    return plugin, "\n".join(manifest) + "\n"


def build(config=Serana):
    dest = config.root / "build"
    dest.mkdir(exist_ok=True)
    ck = GAME / "TOOLS/+creation kit"
    inc = ";".join(
        map(
            str,
            [
                config.scripts,
                GAME / "SkyrimSE/Data/source/scripts",
                ck / "Data/Source/Scripts",
            ],
        )
    )
    subprocess.run(
        [
            str(ck / "Papyrus Compiler/PapyrusCompiler.exe"),
            config.name,
            "-i=" + inc,
            "-o=" + str(dest),
            "-f=" + str(ck / "Data/Source/Scripts/TESV_Papyrus_Flags.flg"),
        ],
        check=True,
    )
    assets = {}
    data, manifest = plugin(assets, config)
    assets[config.name + ".esp"] = data
    assets["Scripts/" + config.name + ".pex"] = (
        dest / (config.name + ".pex")
    ).read_bytes()
    assets["SEQ/" + config.name + ".seq"] = p(LOCAL + 0x800)
    assets["docs/" + config.name + ".tsv"] = manifest.encode("utf-8-sig")
    archive = dest / f"{config.name}-{VERSION}.zip"
    with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=2) as out:
        for k, v in assets.items():
            out.writestr(k.replace("\\", "/"), v)
    with ZipFile(archive) as check:
        assert check.testzip() is None and len(check.namelist()) == len(assets)
    print(archive, len(assets), sum(k.endswith(".xml") for k in assets), "SMP")


if __name__ == "__main__":
    build()
