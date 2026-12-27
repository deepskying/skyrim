from collections import Counter

from package import CORE, EXTRA, NAMES, OUT, VERSIONS, ZipFile, fields, records, u


def verify():
    counts = Counter()
    files = {}
    dependencies = {}
    for package, ver in zip(NAMES, VERSIONS):
        with ZipFile(OUT / f"{package}-{ver}.zip") as archive:
            assert not archive.testzip()
            names = set(archive.namelist())
            for path in names:
                assert path.lower() not in files, path
                files[path.lower()] = package
                assert not any(
                    s in path.lower()
                    for s in ("bingshuang.esp", "bingshuangreturn.", "bingshuangclaw.")
                )
                if path.endswith((".wav", ".lip")):
                    assert (
                        path[:-4] + (".wav" if path.endswith(".lip") else ".lip")
                        in names
                    ), path
                    assert path.split("/")[2] in names, path
                if path.endswith((".pex", ".dll", ".cfg", ".esp", ".nif")):
                    b = archive.read(path).lower()
                    assert not any(
                        s in b
                        for s in (
                            b"bingshuang.esp",
                            b"bingshuangreturn.esp",
                            b"bingshuangclaw.esp",
                            b"bs00bridge",
                        )
                    ), path
                if not path.endswith((".esp", ".esm")):
                    continue
                rows = list(records(archive.read(path)))
                masters = [
                    v[:-1].decode() for k, v in fields(rows[0][-1]) if k == "MAST"
                ]
                dependencies[path] = masters
                if path in EXTRA:
                    assert masters[-1] == EXTRA[path]
                catalog = {i: t for t, i, _, _ in rows[1:]}
                assert len(catalog) == len(rows) - 1, path
                if rows[0][2] & 0x200:
                    assert all(
                        (i & 0xFFFFFF) < 0x1000
                        for i in catalog
                        if i >> 24 == len(masters)
                    )
                seq = "SEQ/" + path[:-4] + ".seq"
                if seq in names:
                    ids = archive.read(seq)
                    assert all(
                        catalog[u(ids, i)] == "QUST" for i in range(0, len(ids), 4)
                    ), path
                counts.update(catalog.values())
        print(
            package, len(names), sum(x.endswith(".wav") for x in names), "voice paths"
        )
    for selection in ([0], [0, 1], [0, 2], [0, 1, 2, 3]):
        available = {"Skyrim.esm", "Update.esm", "Dragonborn.esm", "Dawnguard.esm"}
        remaining = {
            n: set(m)
            for n, m in dependencies.items()
            if NAMES.index(files[n.lower()]) in selection
        }
        while remaining:
            ready = {n for n, m in remaining.items() if m <= available}
            assert ready, remaining
            available.update(ready)
            for n in ready:
                del remaining[n]
    assert files[CORE.lower()] == NAMES[0]
    print(
        len(files),
        "unique paths",
        len(dependencies),
        "plugins",
        counts["SCEN"],
        "scenes",
    )
    return dependencies


if __name__ == "__main__":
    verify()
