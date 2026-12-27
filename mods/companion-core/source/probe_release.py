"""Rebuild Ice against the released chapter archive without modifying live MO2."""
from zipfile import ZIP_DEFLATED, ZipFile
from package import CHAPTER_VERSIONS, ICE, OUT, VERSIONS, convert, records
from bs_plugin import OUTPUT, PLUGIN, routes, stem
from bs_voice import LINES
from probe_mesh import assets


def build():
    base = OUT / f"Ice-{CHAPTER_VERSIONS[1]}.zip"
    target = OUT / f"Ice-{VERSIONS[1]}.zip"
    assert base != target
    patch = dict(assets())
    with ZipFile(OUTPUT) as src, ZipFile(base) as old:
        patch["Ice.esp"] = convert("Ice.esp", src.read(PLUGIN))
        patch["SKSE/Plugins/Ice.dll"] = src.read("SKSE/Plugins/BingShuang.dll")
        assert patch["SKSE/Plugins/Ice.dll"] == (ICE / "native/build/windows/x64/release/BS00Native.dll").read_bytes()
        for key in list(patch):
            if key.endswith((".nif", ".dds")):
                assert src.read(key) == patch[key]
        for n, (_, ids) in routes().items():
            for i, voice in enumerate(ids, 1):
                assert LINES[voice][0].encode() in patch["Ice.esp"]
                for ext in (".wav", ".lip"):
                    key = stem(n, i) + ext
                    patch[key.replace(PLUGIN, "Ice.esp")] = src.read(key)
        for key in old.namelist():
            if key.lower().endswith("/eyes15.dds"):
                patch[key] = (ICE / "appearance/iris.dds").read_bytes()
        before = {i:(t,b) for t,i,_,b in records(old.read("Ice.esp"))}
        after = {i:(t,b) for t,i,_,b in records(patch["Ice.esp"])}
        assert before.keys() <= after.keys()
        assert all(after[i] == v for i,v in before.items() if v[0] not in {"TES4","INFO","DIAL","QUST"})
        tmp = target.with_suffix(".partial")
        with ZipFile(tmp, "w", ZIP_DEFLATED, compresslevel=2) as out:
            for key in old.namelist():
                if key not in patch and not key.startswith("Sound/Voice/Ice.esp/"):
                    out.writestr(key,old.read(key))
            for key, data in patch.items():
                out.writestr(key,data)
        with ZipFile(tmp) as check:
            assert check.testzip() is None
            # Two old responses repeated the purity explanation. Their INFO
            # records now have fewer TRDT fields and no longer use these files.
            removed = {f"Sound/Voice/Ice.esp/BSIceVoice/{key}.{ext}"
                       for key in ("bs00_bsn025_00000c19_3","bs00_bsn026_00000c1a_2")
                       for ext in ("wav","lip")}
            assert set(old.namelist()) - set(check.namelist()) == removed
            assert all(check.read(k) == data for k,data in patch.items())
        tmp.replace(target)
    print(target)


def dev_bundle():
    """Keep dev's private hair, wardrobe, and blue iris without changing its profile."""
    from bundle_hair import MODS, wardrobe_paths
    from white_hair import plugin
    live, = [d for d in MODS.glob("*-Ice") if (d / "Ice.esp").is_file()]
    overrides = {f.as_posix(): (live/f).read_bytes() for f in wardrobe_paths(live, "Ice")}
    for f in ("meshes/bingshuang/YunDao_Hdt/Hair/Angelw.nif",
              "meshes/actors/character/FaceGenData/facegeom/Ice.esp/00000805.nif"):
        overrides[f] = (live/f).read_bytes()
    target = OUT / f"Ice-{VERSIONS[1]}-dev.zip"
    tmp = target.with_suffix(".partial")
    with ZipFile(OUT / f"Ice-{VERSIONS[1]}.zip") as src:
        overrides["Ice.esp"] = plugin(src.read("Ice.esp"), "Ice.esp")
        with ZipFile(tmp, "w", ZIP_DEFLATED, compresslevel=2) as out:
            for key in src.namelist():
                if key not in overrides:
                    out.writestr(key,src.read(key))
            for key, data in overrides.items():
                out.writestr(key,data)
        with ZipFile(tmp) as check:
            assert check.testzip() is None
            assert set(check.namelist()) == set(src.namelist()) | set(overrides)
            assert all(check.read(k) == data for k,data in overrides.items())
    tmp.replace(target)
    print(target)


if __name__ == "__main__":
    import sys
    if "--dev-only" not in sys.argv:
        build()
    if "--dev" in sys.argv or "--dev-only" in sys.argv:
        dev_bundle()
