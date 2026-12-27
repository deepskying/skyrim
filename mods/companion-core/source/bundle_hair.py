"""Bundle each active dev wardrobe with its owner, retaining all saved FormIDs."""

import argparse
from datetime import datetime
from pathlib import Path
import shutil
import subprocess
from zipfile import ZipFile, ZIP_DEFLATED

OUT = Path(__file__).resolve().parents[1] / "build"
MO = Path.home() / "Desktop/games/+skyrim/MO2"
MODS = MO / "mods"
DEV = MO / "profiles/dev"
LIST = DEV / "modlist.txt"
BUNDLES = {
    "Ice": ("BSHairWardrobe", "bingshuang", 28, "3.1.0", "3.1.1"),
    "SeranaNocturne": ("SNHairWardrobe", "serananocturne", 27, "1.1.1", "1.1.2"),
}


def wardrobe_paths(base, owner):
    key, prefix, n, _, _ = BUNDLES[owner]
    paths = [
        Path(key + ".esp"),
        Path("Scripts", key + ".pex"),
        Path("SEQ", key + ".seq"),
        Path("docs", key + ".tsv"),
    ]
    for kind in ("meshes", "textures"):
        paths.extend(
            f.relative_to(base)
            for f in (base / kind / prefix / "wardrobe").rglob("*")
            if f.is_file()
        )
    assert all((base / f).is_file() for f in paths)
    assert sum(f.suffix == ".nif" for f in paths) == n
    return paths


def files(base):
    return {
        f.relative_to(base): f
        for f in base.rglob("*")
        if f.is_file() and f != base / "meta.ini"
    }


def archive(owner, version, combined):
    target = OUT / f"{owner}-{version}.zip"
    tmp = target.with_suffix(".zip.tmp")
    with ZipFile(tmp, "x", ZIP_DEFLATED, compresslevel=2) as z:
        for rel, src in sorted(combined.items()):
            z.write(src, rel.as_posix())
    with ZipFile(tmp) as z:
        assert len(z.namelist()) == len(combined)
        for rel, src in combined.items():
            assert z.read(rel.as_posix()) == src.read_bytes(), rel
    tmp.replace(target)
    print(target, flush=True)


def idle():
    processes = subprocess.check_output(["tasklist", "/FO", "CSV", "/NH"]).lower()
    assert all(
        name not in processes
        for name in (b'"skyrimse.exe"', b'"skse64_loader.exe"', b'"creationkit.exe"')
    )


def main():
    if not __debug__:
        raise RuntimeError("Run without -O")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apply", action="store_true")
    apply = parser.parse_args().apply
    original = LIST.read_bytes()
    lines = original.splitlines(keepends=True)
    active = [
        MODS / s[1:]
        for s in original.decode("utf-8-sig").splitlines()
        if s.startswith("+")
    ]

    def provider(plugin):
        (folder,) = [d for d in active if (d / (plugin + ".esp")).is_file()]
        assert folder.resolve().parent == MODS.resolve() and not folder.is_junction()
        return folder

    plans = []
    for owner, (key, _, _, old, new) in BUNDLES.items():
        base, addon = provider(owner), provider(key)
        for filename, prefix in (("plugins.txt", "*"), ("loadorder.txt", "")):
            order = (DEV / filename).read_text("utf-8-sig").splitlines()
            assert order.count(prefix + key + ".esp") == 1
            assert order.index(prefix + owner + ".esp") < order.index(
                prefix + key + ".esp"
            )
        paths = wardrobe_paths(addon, owner)
        print(owner, len(paths), "wardrobe files", flush=True)
        if base == addon:
            continue
        assert active.index(addon) + 1 == active.index(base)
        assert set(files(addon)) == set(paths)
        assert all(not (base / r).exists() for r in paths)
        meta = base / "meta.ini"
        previous = meta.read_bytes()
        tag = ("version=" + old).encode()
        assert previous.count(tag) == 1
        lines = [s for s in lines if s.rstrip(b"\r\n") != ("+" + addon.name).encode()]
        plans.append(
            (
                owner,
                base,
                addon,
                paths,
                meta,
                previous,
                previous.replace(tag, ("version=" + new).encode()),
            )
        )
    if not plans or not apply:
        return
    idle()
    backup = OUT / datetime.now().strftime("hair-before-%Y%m%d-%H%M%S")
    backup.mkdir(parents=True)
    print(backup, flush=True)
    for filename in ("modlist.txt", "plugins.txt", "loadorder.txt"):
        shutil.copy2(DEV / filename, backup / filename)
    for owner, base, addon, paths, meta, previous, _ in plans:
        shutil.copy2(meta, backup / (owner + ".ini"))
        archive(owner, BUNDLES[owner][-1], files(base) | files(addon))
    idle()
    assert LIST.read_bytes() == original
    created = []
    try:
        for owner, base, addon, paths, meta, previous, updated in plans:
            assert meta.read_bytes() == previous
            for r in paths:
                target = base / r
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open("xb") as out:
                    created.append(target)
                    out.write((addon / r).read_bytes())
                assert target.read_bytes() == (addon / r).read_bytes()
            assert set(wardrobe_paths(base, owner)) == set(paths)
            meta.write_bytes(updated)
            addon.rename(backup / addon.name)
        LIST.write_bytes(b"".join(lines))
        assert len(original.splitlines()) - len(LIST.read_bytes().splitlines()) == len(
            plans
        )
        for filename in ("plugins.txt", "loadorder.txt"):
            assert (DEV / filename).read_bytes() == (backup / filename).read_bytes()
    except BaseException:
        for _, _, addon, _, meta, previous, _ in plans:
            if (backup / addon.name).exists():
                (backup / addon.name).rename(addon)
            meta.write_bytes(previous)
        LIST.write_bytes(original)
        for path in created:
            path.unlink()
        raise


if __name__ == "__main__":
    main()
