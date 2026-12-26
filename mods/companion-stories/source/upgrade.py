"""Upgrade the two components in place without changing profiles or standalone follower files."""
from datetime import datetime
import os, io, wave
import shutil
import subprocess
import zipfile
from verify import MO, mods, OUT, verify, records, VERSION


def offline():
    processes = subprocess.check_output(["tasklist", "/fo", "csv"]).lower()
    if any(name in processes for name in (b"skyrimse.exe", b"skse64_loader.exe", b"creationkit.exe")):
        raise RuntimeError("Skyrim or Creation Kit is running")


def prepare():
    verify()
    changes = {}
    for plugin, folder in mods.items():
        root = MO / "mods" / folder
        assert root.resolve() == root
        with zipfile.ZipFile(OUT / (plugin + "-0.3.0.zip")) as old, zipfile.ZipFile(
            OUT / (plugin + "-" + VERSION + ".zip")
        ) as new:
            names=set(old.namelist())
            assert names<=set(new.namelist())
            def index(pack):
                return {fid: (kind, flags, body) for kind, fid, flags, body in
                        records(pack.read(plugin + ".esp")) if kind != "TES4"}
            before, after = index(old), index(new)
            assert before == after
            print(plugin, len(before), "original records unchanged")
            for entry in new.namelist():
                target = root / entry
                assert target.is_relative_to(root) and target.resolve() == target
                prior = old.read(entry) if entry in names else None
                data = new.read(entry)
                if prior is None:
                    assert entry.startswith("Sound/Voice/CompanionStories.esp/") and entry.endswith(".lip")
                    assert entry[:-4]+".wav" in names
                installed = target.read_bytes() if target.exists() else None
                assert installed in (prior, data), target
                if prior and prior != data and entry.endswith((".wav", ".lip", ".seq")):
                    assert entry.endswith(".wav") and entry[:-4]+".lip" not in names, entry
                    with wave.open(io.BytesIO(prior)) as w:
                        assert not any(w.readframes(w.getnframes())), entry
                if installed != data:
                    changes[target] = installed, data
    meta = MO / "mods" / mods["CompanionStories"] / "meta.ini"
    raw = meta.read_bytes()
    version = b"version=" + VERSION.encode()
    if b"version=0.3.0" in raw:
        changes[meta] = raw, raw.replace(b"version=0.3.0", version)
    else:
        assert version in raw
    return changes


def apply(changes):
    offline()
    if not changes:
        verify(True)
        return
    backup = MO.parent / "mod-backups" / datetime.now().strftime("CompanionStories-before-031-%Y%m%d-%H%M%S")
    backup.mkdir()
    print("Backup", backup, flush=True)
    for path, (old, data) in changes.items():
        rel = path.relative_to(MO)
        if old is not None:
            dest = backup / "previous" / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, dest)
            assert dest.read_bytes() == old
        temp = backup / "stage" / rel
        temp.parent.mkdir(parents=True, exist_ok=True)
        temp.write_bytes(data)
    (backup / "added.txt").write_text("\n".join(str(p.relative_to(MO)) for p, (old, _) in changes.items()
                                               if old is None), encoding="utf8")
    written = []
    try:
        offline()
        for path, (old, data) in changes.items():
            assert (path.read_bytes() if path.exists() else None) == old
            path.parent.mkdir(parents=True, exist_ok=True)
            os.replace(backup / "stage" / path.relative_to(MO), path)
            written.append(path)
        verify(True)
    except BaseException:
        for path in reversed(written):
            old, data = changes[path]
            if path.read_bytes() == data:
                if old is None:
                    path.unlink()
                else:
                    shutil.copy2(backup / "previous" / path.relative_to(MO), path)
        raise


if __name__ == "__main__":
    import sys
    if not __debug__:
        raise RuntimeError("Assertions required")
    delta = prepare()
    print(len(delta), "changed or added files")
    if sys.argv[1:] == ["--apply"]:
        apply(delta)
