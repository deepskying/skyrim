"""Update the existing private MO2 folder. No profile or plugin-list edits."""

from pathlib import Path
import hashlib, re, shutil, subprocess, tempfile, zipfile
from datetime import datetime
from bs_plugin import GAME, BASE, OUTPUT, VERSION, PLUGIN, routes, stem, verify


def digest(folder):
    paths = list(folder.rglob("*"))
    if any(p.is_symlink() or p.is_junction() for p in [folder, *paths]):
        raise ValueError("Linked directory in installation")
    return {
        p.relative_to(folder).as_posix(): hashlib.sha256(p.read_bytes()).digest()
        for p in paths
        if p.is_file()
    }


def offline():
    running = subprocess.check_output(["tasklist", "/fo", "csv"]).lower()
    if any(
        p in running
        for p in (b"skyrimse.exe", b"skse64_loader.exe", b"creationkit.exe")
    ):
        raise RuntimeError("Close game and CK before installation")


def install():
    offline()
    mo = GAME / "MO2"
    current = mo / "mods/随从模组-冰霜-BingShuang"
    backups = mo / "BingShuang-backups"
    backups.mkdir(exist_ok=True)
    if (
        current.resolve() != current
        or backups.resolve() != backups
        or not (mo / "ModOrganizer.exe").is_file()
    ):
        raise ValueError("Unexpected MO2 path")
    original = digest(current)
    with zipfile.ZipFile(BASE.with_name("BingShuang-2.5.0.zip")) as baseline:
        for name in baseline.namelist():
            if not name.endswith("/") and hashlib.sha256(
                baseline.read(name)
            ).digest() != original.get(name):
                raise ValueError(f"Base file changed: {name}")
    graph = routes()
    with tempfile.TemporaryDirectory(dir=backups) as temp:
        stage = Path(temp) / current.name
        shutil.copytree(current, stage)
        with zipfile.ZipFile(OUTPUT) as archive:
            for name in archive.namelist():
                if (stage / name).exists() and name not in baseline.namelist():
                    raise ValueError(name)
            archive.extractall(stage)
        removed = set(baseline.namelist()) - set(archive.namelist())
        for name in removed:
            assert re.fullmatch(
                r"Sound/Voice/BingShuang\.esp/[^/]+/bs00_bsn\d{3}_[a-f0-9]{8}_\d+\.(wav|lip)",
                name,
            )
            replacement = re.sub(r"bs00_bsn\d{3}_", "bs00talk__", name)
            assert (stage / name).read_bytes() == (stage / replacement).read_bytes()
            (stage / name).unlink()
        meta = stage / "meta.ini"
        data, n = re.subn(
            rb"(?m)^version=2\.5\.0(?=\r?$)",
            b"version=" + VERSION.encode(),
            meta.read_bytes(),
        )
        if n != 1:
            raise ValueError("Unexpected installed version")
        meta.write_bytes(data)
        verify((stage / PLUGIN).read_bytes(), graph)
        for i, (_, takes) in graph.items():
            for pos in range(1, len(takes) + 1):
                for ext in (".wav", ".lip"):
                    if (stage / (stem(i, pos) + ext)).stat().st_size < 20:
                        raise ValueError(i)
        expected = digest(stage)
        assert set(original) - removed <= set(expected)
        backup = backups / datetime.now().strftime("BS00-before-%Y%m%d-%H%M%S")
        backup.mkdir()
        if digest(current) != original:
            raise RuntimeError("Installation changed")
        offline()
        current.rename(backup / current.name)
        try:
            stage.rename(current)
            if digest(current) != expected:
                raise RuntimeError("Post-install check failed")
        except BaseException:
            if current.exists():
                current.rename(stage)
            (backup / current.name).rename(current)
            raise
        print("Backup:", backup, "Verified:", len(expected), "files")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Assertions required")
    import argparse
    import time

    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--after-exit",
        action="store_true",
        help="Wait for the current game session before installing once",
    )
    if parser.parse_args().after_exit:
        with OUTPUT.open("rb") as archive:
            package = hashlib.file_digest(archive, "sha256").digest()
        print(datetime.now(), "Waiting for Skyrim and CK to exit", VERSION, flush=True)
        while True:
            try:
                offline()
            except RuntimeError:
                time.sleep(3)
                continue
            break
        with OUTPUT.open("rb") as archive:
            if hashlib.file_digest(archive, "sha256").digest() != package:
                raise RuntimeError("Package changed while waiting")
        print(datetime.now(), "Starting installation", VERSION, flush=True)
    install()
