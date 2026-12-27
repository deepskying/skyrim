import filecmp
import os
import shutil
import subprocess
import sys
from datetime import datetime

from package import GAME, ICE, NAMES, OUT, VERSIONS, compile_script, convert, face
from verify import verify

MO = GAME / "MO2"
MODS = MO / "mods"
PROFILE = MO / "profiles/dev"
STAGE = OUT / "dev"
OLD = [
    "随从模组-冰霜-BingShuang",
    "随从增强-瑟拉娜-SeranaNocturne",
    "随从剧情-同行故事-CompanionStories",
    "随从剧情-冰霜的家-BSHome",
    "捏脸模组-冰霜捏脸-BingShuang-HairLab",
    "随从模组-冰霜发型轮换-BSHairWardrobe",
    "----兼容-冰霜-PostHalloween",
]
NEW = [
    "随从框架-同行框架-CompanionCore",
    OLD[0].replace("BingShuang", "Ice"),
    OLD[1],
    OLD[2],
    OLD[4].replace("BingShuang", "Ice"),
    OLD[5],
    OLD[6],
]


def settings():
    outputs = {}
    for key in ("modlist", "plugins", "loadorder"):
        f = PROFILE / (key + ".txt")
        lines = f.read_text("utf-8-sig").splitlines()
        if key == "modlist":
            for name in OLD:
                assert lines.count("+" + name) == 1, name
            lines.remove("+" + OLD[3])
            lines.insert(lines.index("+" + OLD[1]) + 1, "+" + NEW[0])
        else:
            prefix = "*" if key == "plugins" else ""
            for name in [
                "BingShuang.esp",
                "BingShuangReturn.esp",
                "BSHome.esp",
                "SeranaNocturne.esp",
                "CompanionStories.esp",
            ]:
                assert lines.count(prefix + name) == 1, name
            lines.insert(
                1 if prefix else lines.index("Dragonborn.esm") + 1,
                prefix + "CompanionCore.esm",
            )
            start = lines.index(prefix + "BSHome.esp") + 1
            lines[start:start] = [
                prefix + n
                for n in (
                    "IceClaw.esp",
                    "SeranaNocturneClaw.esp",
                    "CompanionStoriesClaw.esp",
                    "CompanionStoriesBlade.esp",
                    "BSCollege.esp",
                )
            ]
        lines = [
            s.replace("BingShuang", "Ice")
            if any(s[1:] == n for n in OLD)
            or key != "modlist"
            and s.lstrip("*").startswith("BingShuang")
            else s
            for s in lines
        ]
        assert all(
            lines.count(s) == 1
            for s in lines
            if "CompanionCore" in s or "BSCollege" in s
        )
        outputs[f] = "\r\n".join(lines).encode("utf8") + b"\r\n"
    return outputs


def stage(refresh=False):
    if not refresh:
        settings()
        for name in set(NEW) - set(OLD):
            assert not (MODS / name).exists(), name
    if STAGE.exists():
        assert STAGE.resolve().parent == OUT.resolve() and not STAGE.is_symlink()
        shutil.rmtree(STAGE)
    STAGE.mkdir(parents=True)
    for name, package, version in zip(NEW, NAMES, VERSIONS):
        d = STAGE / name
        shutil.copytree(OUT / package, d)
        (d / "meta.ini").write_text(
            f"[General]\ngameName=SkyrimSE\nmodid=0\nversion={version}\n"
        )
    if refresh:
        return
    for i in (4, 5, 6):
        dest = STAGE / NEW[i]
        for src in (MODS / OLD[i]).rglob("*"):
            if not src.is_file():
                continue
            target = dest / src.relative_to(MODS / OLD[i]).as_posix().replace(
                "BingShuang", "Ice"
            )
            target.parent.mkdir(parents=True, exist_ok=True)
            data = src.read_bytes()
            if src.suffix == ".esp":
                data = convert(target.name, data)
            if src.suffix == ".nif":
                data = face(data)
            if src.suffix == ".jslot":
                data = data.replace(b"BingShuang-HairLab", b"Ice-HairLab")
            target.write_bytes(data)
    compile_script(ICE / "packaging/BSHairWardrobe.psc", STAGE / NEW[5])
    for f in STAGE.rglob("*"):
        if f.is_file() and f.suffix in [".esp", ".jslot", ".pex", ".dll", ".nif"]:
            assert b"bingshuang.esp" not in f.read_bytes().lower(), f
    print("Prepared", len(NEW), "directories")


def check(base, manifest, preserved=None):
    preserved = preserved or {}
    for rel, expected in preserved.items():
        assert (base / rel).read_bytes() == expected, rel
    for index, name in enumerate(NEW[:4]):
        for f in (OUT / NAMES[index]).rglob("*"):
            if f.is_file():
                if name / f.relative_to(OUT / NAMES[index]) in preserved:
                    continue
                assert filecmp.cmp(
                    f, base / name / f.relative_to(OUT / NAMES[index]), shallow=False
                ), f
    lines = (PROFILE / "modlist.txt").read_text("utf-8-sig").splitlines()
    bundled = (base / NEW[1] / "BSHairWardrobe.esp").is_file()
    assert all(lines.count("+" + n) == 1 for n in NEW if not (bundled and n == NEW[5]))
    if bundled:
        assert "+" + NEW[5] not in lines
        assert (base / NEW[2] / "SNHairWardrobe.esp").is_file()
    assert all("+" + n not in lines for n in set(OLD) - set(NEW))
    for profile, prefix in [("plugins", "*"), ("loadorder", "")]:
        order = (PROFILE / (profile + ".txt")).read_text("utf-8-sig").splitlines()
        assert not any("BingShuang" in line for line in order)
        for name, masters in manifest.items():
            assert order.count(prefix + name) == 1, name
            for master in masters:
                if master in manifest:
                    assert order.index(prefix + master) < order.index(prefix + name), (
                        master,
                        name,
                    )
        for patch in (
            "Ice-HairLab.esp",
            "Ice - PostHalloween.esp",
            "BSHairWardrobe.esp",
            *(["SNHairWardrobe.esp"] if bundled else []),
        ):
            assert order.count(prefix + patch) == 1, patch
    print("Verified dev load order and all four packages")


def install(manifest, refresh=False, preserved=None):
    previous = NEW[:4] if refresh else OLD
    incoming = NEW[:4] if refresh else NEW

    def idle():
        listing = subprocess.check_output(["tasklist.exe", "/FO", "CSV", "/NH"]).lower()
        assert all(
            b'"' + proc + b'.exe"' not in listing
            for proc in (b"modorganizer", b"skyrimse", b"skse64_loader")
        )

    idle()
    settings_new = {} if refresh else settings()
    if refresh and "CompanionStoriesBlade.esp" in manifest:
        for profile, prefix in [("plugins", "*"), ("loadorder", "")]:
            f = PROFILE / (profile + ".txt")
            data = f.read_bytes()
            lines = data.decode("utf-8-sig").splitlines()
            anchor = prefix + "CompanionStoriesClaw.esp"
            plugin = prefix + "CompanionStoriesBlade.esp"
            assert lines.count(anchor) == 1
            if plugin not in lines:
                assert not any(line.lstrip("*") == "CompanionStoriesBlade.esp" for line in lines)
                sep = b"\r\n" if b"\r\n" in data else b"\n"
                offset = sum(map(len, data.splitlines(True)[:lines.index(anchor)+1]))
                assert data[:offset].endswith(sep)
                settings_new[f] = data[:offset] + plugin.encode() + sep + data[offset:]
    root = MO / "CompanionCore-backups" / datetime.now().strftime("%Y%m%d-%H%M%S")
    root.mkdir(parents=True, exist_ok=False)
    print("Backup", root, flush=True)
    for filename in ("plugins.txt", "loadorder.txt", "modlist.txt"):
        shutil.copy2(PROFILE / filename, root / filename)
    for name in previous:
        assert (MODS / name).resolve().parent == MODS.resolve() and (
            MODS / name
        ).is_dir()
    for name in incoming:
        assert (STAGE / name).resolve().parent == STAGE.resolve() and (
            STAGE / name
        ).is_dir()
        if name not in previous:
            assert not (MODS / name).exists()
    idle()
    for rel, expected in (preserved or {}).items():
        assert (MODS / rel).read_bytes() == expected, rel
    moved = []
    added = []
    try:
        for name in previous:
            (MODS / name).rename(root / name)
            moved.append(name)
        for name in incoming:
            (STAGE / name).rename(MODS / name)
            added.append(name)
        for f, data in settings_new.items():
            tmp = f.with_suffix(".cc-new")
            with tmp.open("xb") as out:
                out.write(data)
            os.replace(tmp, f)
        check(MODS, manifest, preserved)
    except BaseException:
        for f in settings_new:
            shutil.copy2(root / f.name, f)
        for name in added:
            (MODS / name).rename(STAGE / name)
        for name in moved:
            (root / name).rename(MODS / name)
        raise


if __name__ == "__main__":
    manifest = verify()
    if sys.argv[1:] == ["--check"]:
        check(MODS, manifest)
    else:
        refresh = sys.argv[1:] == ["--refresh"]
        stage(refresh)
        if refresh or sys.argv[1:] == ["--install"]:
            install(manifest, refresh)
