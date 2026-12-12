"""Capture only the files used by the builder, without changing MO2."""

import argparse
import hashlib
import json
import zipfile
from pathlib import Path

from build import ARCHIVE, MANIFEST, build, resource_path, workspace


def capture(mo):
    lines = (mo / "profiles/-clean-/modlist.txt").read_text("utf-8-sig").splitlines()
    roots = (
        [mo / "overwrite"]
        + [mo / "mods" / line[1:] for line in lines if line.startswith("+")]
        + [mo.parent / "SkyrimSE/Data"]
    )
    hashes = {}
    with workspace() as tmp:
        tmp = Path(tmp)
        target = tmp / "inputs.zip"
        with zipfile.ZipFile(
            target, "w", zipfile.ZIP_DEFLATED, compresslevel=2
        ) as archive:

            def read(name):
                key = resource_path(name)
                if Path(key).anchor or ".." in Path(key).parts:
                    raise ValueError(name)
                f = next((d / name for d in roots if (d / name).is_file()), None)
                if f is None:
                    raise FileNotFoundError(name)
                data = f.read_bytes()
                digest = hashlib.sha256(data).hexdigest()
                if key not in hashes:
                    archive.writestr(key, data)
                    hashes[key] = digest
                elif hashes[key] != digest:
                    raise ValueError(f"Input changed while reading {name}")
                return data

            build(read, tmp / "check")
        if MANIFEST.exists() and hashes != json.loads(MANIFEST.read_text("utf8")):
            raise ValueError(
                "Input hashes changed. Original manifest and archive retained."
            )
        if not MANIFEST.exists():
            MANIFEST.write_text(
                json.dumps(hashes, indent=2, sort_keys=True) + "\n", "utf8"
            )
        target.replace(ARCHIVE)
        print(f"Captured {len(hashes)} inputs in {ARCHIVE}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("mo2", type=Path)
    if not __debug__:
        raise SystemExit("Run without -O")
    capture(parser.parse_args().mo2.resolve())
