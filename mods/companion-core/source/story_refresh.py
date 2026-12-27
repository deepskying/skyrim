"""Verify a chapter-only release and refresh a clean dev profile after MO2 exits."""
import subprocess
import sys
import time
from zipfile import ZipFile
from bundle_hair import BUNDLES, wardrobe_paths

from dev import MODS, NEW, STAGE, check, install, stage
from package import CHAPTER_VERSIONS, NAMES, OUT, PREVIOUS, VERSIONS, fields, records
from verify import verify


def chapter_records(data):
    # INFO emotion is intentionally changed. All existing dialogue, conditions,
    # quest references, branch IDs and subtitles must survive the update.
    return {
        fid: (kind, flags, [(k, v) for k, v in fields(body) if k != "TRDT"])
        for kind, fid, flags, body in records(data)
        if kind not in ("TES4", "QUST")
    }


def validate(check_dev=False):
    preserved = {}
    VERSIONS[:] = CHAPTER_VERSIONS
    manifest = verify()
    old_voices = new_voices = 0
    allowed = {
        "CompanionCore.esm", "SKSE/Plugins/CSClaw.dll", "Scripts/CSClawBridge.pex",
        "IceClaw.esp", "SeranaNocturneClaw.esp", "CompanionStoriesClaw.esp",
    }
    for name, version, prev, mod in zip(NAMES, VERSIONS, PREVIOUS, NEW[:4]):
        live = MODS / mod
        with ZipFile(OUT / f"{name}-{prev}.zip") as old, ZipFile(OUT / f"{name}-{version}.zip") as new:
            before, after = set(old.namelist()), set(new.namelist())
            assert before <= after
            assert all(
                k in {"CompanionStoriesBlade.esp", "SEQ/CompanionStoriesBlade.seq"}
                or (("Claw.esp/" in k or "CompanionStoriesBlade.esp/" in k) and k.endswith((".wav", ".lip")))
                for k in after - before
            ), [k for k in after-before if not k.endswith((".wav", ".lip"))]
            if check_dev:
                actual = {f.relative_to(live).as_posix() for f in live.rglob("*") if f.is_file()}
                # A chapter-only upgrade must retain the bundled wardrobe and private tints.
                if name in BUNDLES and (live / (BUNDLES[name][0] + ".esp")).is_file():
                    paths = {p.as_posix() for p in wardrobe_paths(live, name)}
                    assert paths.isdisjoint(before | after)
                    actual -= paths
                    tint_files = {
                        "Ice": {"Ice.esp", "meshes/bingshuang/YunDao_Hdt/Hair/Angelw.nif",
                                "meshes/actors/character/FaceGenData/facegeom/Ice.esp/00000805.nif"},
                        "SeranaNocturne": {"SeranaNocturne.esp",
                            "meshes/serananocturne/appearance/yundao_hdt/hair/bellaw.nif"},
                    }[name]
                    assert tint_files <= before
                    for k in paths | tint_files:
                        f = live / k
                        assert f.resolve() == f and f.is_file(), f
                        preserved[f.relative_to(MODS)] = f.read_bytes()
                # Keep the local outfit trial, including its extra model and texture files.
                if name=="SeranaNocturne":
                    appearance="SeranaNocturne - Appearance.esp"
                    extras={k for k in actual-before if k.lower().startswith((
                        "meshes/serananocturne/appearance/", "textures/serananocturne/appearance/"))}
                    for k in extras | {appearance}:
                        f=live/k
                        assert f.resolve()==f and f.is_file(), f
                        preserved[f.relative_to(MODS)]=f.read_bytes()
                    actual-=extras
                # A profile may still have the original 1.0.0 Serana package.
                if name=="SeranaNocturne" and actual != before | {"meta.ini"}:
                    with ZipFile(OUT / "SeranaNocturne-1.0.0.zip") as initial:
                        assert actual == set(initial.namelist()) | {"meta.ini"}
                        for k in initial.namelist():
                            if (live / k).relative_to(MODS) not in preserved:
                                assert (live / k).read_bytes() == initial.read(k), live / k
                    live = None
                else:
                    assert actual == before | {"meta.ini"}, (name, (actual ^ before) - {"meta.ini"})
            for k in before:
                data = old.read(k)
                if check_dev and live is not None and (live/k).relative_to(MODS) not in preserved:
                    assert (live / k).read_bytes() == data, live / k
                if k not in allowed:
                    assert new.read(k) == data, k
                elif k.endswith("Claw.esp"):
                    assert chapter_records(data).items() <= chapter_records(new.read(k)).items(), k
            old_voices += sum("Claw.esp/" in k and k.endswith(".wav") for k in before)
            new_voices += sum(k.endswith(".wav") for k in after - before)
    assert (old_voices, new_voices) == (1104, 760)
    print("Unchanged chapter voices:", old_voices, "added:", new_voices, flush=True)
    return manifest, preserved


def idle():
    listing = subprocess.check_output(["tasklist.exe", "/FO", "CSV", "/NH"]).lower()
    return all(b'"' + proc + b'.exe"' not in listing
               for proc in (b"modorganizer", b"skyrimse", b"skse64_loader", b"creationkit"))


def refresh():
    validate(True)
    print("Waiting for MO2, Skyrim and Creation Kit to close", flush=True)
    while True:
        while not idle():
            time.sleep(5)
        time.sleep(6)
        if not idle():
            continue
        manifest, preserved = validate(True)
        stage(True)
        # Only install files from the verified archives, even if a new build started.
        for name, version, mod in zip(NAMES, VERSIONS, NEW[:4]):
            with ZipFile(OUT / f"{name}-{version}.zip") as package:
                root = STAGE / mod
                paths = {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()}
                assert paths == set(package.namelist()) | {"meta.ini"}
                for k in package.namelist():
                    assert (root / k).read_bytes() == package.read(k), k
        for rel, data in preserved.items():
            dest=STAGE / rel
            dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_bytes(data)
        if idle():
            install(manifest, refresh=True, preserved=preserved)
            check(MODS, manifest, preserved)
            return


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Assertions must be enabled")
    if sys.argv[1:] == ["--after-exit"]:
        refresh()
    else:
        validate("--preflight" in sys.argv)
