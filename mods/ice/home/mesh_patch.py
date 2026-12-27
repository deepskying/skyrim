"""Build the standalone BSHome mesh update without rebuilding quests or voices."""

from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

import geometry


def verify_meshes(bundle):
    paths = [p for p in bundle.namelist() if p.startswith("meshes/BSHome/") and p.endswith(".nif")]
    assert len(set(paths)) == len(paths) == 14
    assert "meshes/BSHome/Confluence.nif" in paths
    for path in paths:
        data = bundle.read(path)
        stream = BytesIO(data)
        stream.readline()
        stream.read(17)  # SSE version, endian, user version, block count, stream version

        def number(size):
            return int.from_bytes(stream.read(size), "little")

        for _ in range(3):
            stream.read(number(1))
        types = [stream.read(number(4)) for _ in range(number(2))]
        # The footer declares block zero as the only root.
        assert data[-8:] == geometry.pack("II", 1, 0), path
        assert types[number(2)] == b"BSFadeNode", path


if __name__ == "__main__":
    build = Path(__file__).resolve().parents[1] / "build"
    build.mkdir(exist_ok=True)
    target = build / "BingShuang-Home-MeshFix-1.0.0.zip"
    with TemporaryDirectory(dir=build) as tmp:
        out = Path(tmp)
        geometry.make(out)
        with ZipFile(out / target.name, "w", ZIP_DEFLATED) as bundle:
            for path in sorted((out / "meshes/BSHome").glob("*.nif")):
                bundle.write(path, path.relative_to(out).as_posix())
        with ZipFile(out / target.name) as bundle:
            verify_meshes(bundle)
        (out / target.name).replace(target)
    print(target)
