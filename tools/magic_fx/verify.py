import struct
import re
from zipfile import ZipFile


def verify(path, expected):
    with ZipFile(path) as archive:
        entries = {p.lower(): p for p in archive.namelist()}
        assert len(entries) == len(archive.namelist())
        models = [
            v for k, v in entries.items() if "/magic/" in k and k.endswith(".nif")
        ]
        assert len(models) == expected
        used = set()
        for f in models:
            data = archive.read(f)
            paths = re.findall(rb"(?i)textures\\[\w\\]+\.dds", data)
            assert paths and len(paths) % 3 == 0, f
            for p in paths:
                key = p.decode().lower().replace("\\", "/")
                assert key in entries, (f, key)
                if key in used:
                    continue
                used.add(key)
                tex = archive.read(entries[key])
                assert tex.startswith(b"DDS |") and len(tex) > 128
                height, width = struct.unpack_from("<II", tex, 12)
                assert min(height, width) >= 16
        print(f"{path}: {len(models)} meshes, {len(used)} resolved DDS files")
