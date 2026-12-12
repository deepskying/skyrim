"""Exercise package installation and rollback in a disposable MO2 layout."""

import zipfile
from unittest.mock import patch

from deploy import MAIN, PATCH, build, deploy, digest


def test_update():
    if not __debug__:
        raise RuntimeError("Do not disable validation")
    with build.workspace() as mo:
        mods = mo / "mods"
        (mo / "ModOrganizer.exe").touch()
        with (
            zipfile.ZipFile(build.ARCHIVE) as inputs,
            patch.object(build, "private_path", lambda s: s),
        ):
            build.build(build.offline_reader(inputs), mods / MAIN)
        (mods / PATCH).mkdir()
        (mods / MAIN / build.BRIDGE).rename(mods / PATCH / build.BRIDGE)
        for name in (MAIN, PATCH):
            (mods / name / "meta.ini").write_bytes(b"[General]\r\nversion=1.2.1\r\n")
        old = digest(mods)
        backup = deploy(mo)
        build.verify(mods / MAIN, mods / PATCH)
        new = digest(mods)
        assert all("sooyeon" not in name.lower() for name in new)
        assert len(new) == len(old)
        assert (mods / PATCH / build.BRIDGE).read_bytes() == (
            mo / "BingShuang-backups" / backup / PATCH / build.BRIDGE
        ).read_bytes()
        deploy(mo, backup)
        assert digest(mods) == old
        print("Verified upgrade and exact rollback")


if __name__ == "__main__":
    test_update()
