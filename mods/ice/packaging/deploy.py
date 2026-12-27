"""Update existing MO2 folders with a reversible, same-volume directory swap."""

import argparse
import hashlib
import re
import shutil
import subprocess
import sys
import tempfile
import uuid
import zipfile
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "source"))
import build

MAIN = "随从模组-冰霜-BingShuang"
PATCH = "----兼容-冰霜-PostHalloween"


def validate(folder, parent):
    if not folder.is_dir() or folder.resolve() != parent.resolve() / folder.name:
        raise ValueError(f"Unexpected path: {folder}")
    if any(p.is_symlink() or p.is_junction() for p in [folder, *folder.rglob("*")]):
        raise ValueError(f"Linked directory or file: {folder}")


def digest(folder):
    files = {}
    for f in folder.rglob("*"):
        if f.is_file():
            with f.open("rb") as stream:
                files[f.relative_to(folder).as_posix()] = hashlib.file_digest(
                    stream, "sha256"
                ).hexdigest()
    return files


def deploy(mo, restore=None):
    mo = mo.resolve()
    mods = mo / "mods"
    if (
        not (mo / "ModOrganizer.exe").is_file()
        or mods.resolve() != mods
        or mods.is_junction()
    ):
        raise ValueError("Expected a local MO2 installation")
    backups = mo / "BingShuang-backups"
    backups.mkdir(exist_ok=True)
    if backups.resolve() != backups:
        raise ValueError(backups)
    if restore:
        if not re.fullmatch(r"\d{8}-\d{6}-[a-f0-9]{8}", restore):
            raise ValueError(restore)
        validate(backups / restore, backups)
    targets = [MAIN]
    if (mods / PATCH).exists():
        targets.append(PATCH)
    key = datetime.now().strftime("%Y%m%d-%H%M%S-") + uuid.uuid4().hex[:8]
    backup = backups / key
    before = {}
    with tempfile.TemporaryDirectory(dir=backups) as tmp:
        stage = Path(tmp)
        for name in targets:
            current = mods / name
            validate(current, mods)
            esp = build.PLUGIN if name == MAIN else build.BRIDGE
            if not (current / esp).is_file():
                raise ValueError(current)
            before[name] = digest(current)
            dst = stage / name
            if restore:
                original = backups / restore / name
                if not (original / esp).is_file():
                    raise ValueError(original)
                shutil.copytree(original, dst)
                if digest(original) != digest(dst):
                    raise OSError("Restore failed validation")
            else:
                label = "BingShuang" if name == MAIN else "PostHalloween-Bridge"
                with zipfile.ZipFile(
                    build.ROOT / "build" / f"{label}-{build.VERSION}.zip"
                ) as z:
                    for member in z.namelist():
                        if not (dst / member).resolve().is_relative_to(dst.resolve()):
                            raise ValueError(member)
                    z.extractall(dst)
                meta = (current / "meta.ini").read_bytes()
                updated, count = re.subn(
                    rb"(?m)^version=[^\r\n]*",
                    b"version=" + build.VERSION.encode(),
                    meta,
                )
                if count != 1:
                    raise ValueError("Expected a version in meta.ini")
                (dst / "meta.ini").write_bytes(updated)
                # Only retire the previous private layout. Do not drop user-added files.
                unknown = set(before[name]) - set(digest(dst))
                for rel in unknown:
                    # Only retire the exact eye overlay shipped in 2.0.0, never a custom mesh.
                    if (name == MAIN and rel.casefold() == "meshes/bingshuang/magic/eye.nif"
                            and before[name][rel] == "e7bb68316cbab7d05b8762ed61c2bac8430d1ed3e0fa3aeda0aff679ada148ce"):
                        continue
                    replacement = build.private_path(rel)
                    if replacement == rel or not (dst / replacement).is_file():
                        raise ValueError(f"Unmanaged file in {name}: {rel}")
        if not restore:
            build.verify(stage / MAIN, stage / PATCH if PATCH in targets else None)
        backup.mkdir()
        moved = []
        try:
            for name in targets:
                current = mods / name
                if digest(current) != before[name]:
                    raise RuntimeError("Installation changed during staging")
                current.rename(backup / name)
                moved.append(name)
                (stage / name).rename(current)
        except BaseException:
            for name in reversed(moved):
                current = mods / name
                if current.exists():
                    current.rename(stage / name)
                (backup / name).rename(current)
            raise
    return key


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("mo2", type=Path)
    parser.add_argument("--restore", metavar="BACKUP_ID")
    args = parser.parse_args()
    if not __debug__:
        raise SystemExit("Run without -O")
    running = subprocess.check_output(["tasklist", "/fo", "csv"]).lower()
    if any(
        binary in running
        for binary in (b"modorganizer.exe", b"skyrimse.exe", b"skse64_loader.exe")
    ):
        raise SystemExit("Close MO2 and Skyrim before deploying")
    print("Backup ID:", deploy(args.mo2, args.restore))
