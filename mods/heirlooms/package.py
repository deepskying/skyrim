"""Verify the builds and assemble an MO2 overlay for Adventure Workshop 2.17.0."""

from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import re
import sys
from build import BASE, LOCAL, OUT, PARENT, p, records, z


def verify(folder, parent, prefix, mods):
    root = next(mods.glob("*-" + parent))
    original = {
        i: dict(a) for t, i, f, a in records((root / (parent + ".esp")).read_bytes())
    }
    table = {
        i: (t, dict(a))
        for t, i, f, a in records((folder / (prefix + "Heirlooms.esp")).read_bytes())
    }
    assert table[LOCAL + 0x800][1][b"EDID"] == z(prefix + "Heirloom")
    for start, old in [
        (0x810, 0x86D if prefix == "BS" else 0x850),
        (0x820, 0x86D if prefix == "BS" else 0x851),
    ]:
        items = table[LOCAL + start + 4][1][b"INAM"]
        old_items = original[PARENT + old][b"INAM"]
        assert items == p(LOCAL + start) + p(LOCAL + start + 1) + old_items[8:]
        for n in range(2):
            id = LOCAL + start + n
            armor = table[id][1]
            oldarmor = original[int.from_bytes(old_items[n * 4 : n * 4 + 4], "little")]
            assert armor[b"KWDA"] == oldarmor[b"KWDA"] + p(LOCAL + 0x800)
            assert armor[b"BOD2"] == oldarmor[b"BOD2"]
            assert table[id + 5][1][b"CNAM"] == p(id)
            assert armor[b"MODL"] == p(id + 2)
            aa = table[id + 2][1]
            source = original[int.from_bytes(oldarmor[b"MODL"], "little")]
            assert aa[b"RNAM"] == source[b"RNAM"]
            mesh = (folder / "meshes" / aa[b"MOD3"][:-1].decode()).read_bytes()
            base = (root / "meshes" / source[b"MOD3"][:-1].decode()).read_bytes()
            style = Path(aa[b"MOD3"][:-1].decode()).stem[:2].encode()
            assert (
                mesh.replace(
                    b"\\" + style + source[b"MOD3"].split(b"\\")[-1][2:5],
                    b"\\qt" + source[b"MOD3"].split(b"\\")[-1][2:5],
                )
                == base
            )
            for v in re.findall(rb"textures\\[a-zA-Z0-9_\\ ]+\.dds", mesh):
                if v == rb"textures\cubemaps\ore_iron_e.dds" and v in base:
                    continue  # Shared vanilla cubemap from the original outfit.
                assert (folder / v.decode()).exists() or (root / v.decode()).exists(), v
            print(armor[b"FULL"][:-1].decode(), "verified")


def main():
    mods = Path(sys.argv[1]) if len(sys.argv) > 1 else BASE
    release = (
        Path(__file__).parent.parent
        / "workshop/packaging/release/AdventureWorkshop-2.17.1"
    )
    dst = OUT / "CompanionHeirlooms-1.0.0-Workshop-2.17.1.zip"
    sources = {}
    for prefix, parent in [("BS", "BingShuang"), ("SN", "SeranaNocturne")]:
        folder = OUT / (prefix + "Heirlooms-1.0.0")
        verify(folder, parent, prefix, mods)
        for path in folder.rglob("*"):
            if path.is_file() and path.suffix in (".esp", ".nif", ".dds"):
                sources[path.relative_to(folder).as_posix()] = path
    assert len(sources) == 24
    dll = "SKSE/Plugins/EquipmentWorkshop.dll"
    sources[dll] = release / dll
    for keyword in [b"BSHeirloom", b"SNHeirloom"]:
        assert keyword in sources[dll].read_bytes()
    for ui in ["MeridianUI/equipmentworkshop", "PrismaUI/views/DurabilityManager"]:
        view = release / ui
        html = (view / "index.html").read_text("utf8")
        assets = re.findall(r'assets/[^"]+?\.(?:js|css)', html)
        assert len(assets) >= 2
        for file in ["index.html", *assets]:
            sources[ui + "/" + file] = view / file
    with ZipFile(dst, "w", ZIP_DEFLATED, compresslevel=3) as archive:
        for name, path in sorted(sources.items()):
            archive.write(path, name)
    with ZipFile(dst) as archive:
        assert archive.testzip() is None
        assert set(archive.namelist()) == set(sources)
    print(dst)


if __name__ == "__main__":
    main()
