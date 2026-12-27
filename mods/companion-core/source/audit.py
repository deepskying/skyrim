from package import GAME, NAMES, OUT, shutil, subprocess


def audit():
    stage = OUT / "audit"
    stage.mkdir(exist_ok=True)
    for master in ["Skyrim.esm", "Update.esm", "Dawnguard.esm", "Dragonborn.esm"]:
        path = stage / master
        if not path.exists():
            path.hardlink_to(GAME / "SkyrimSE/Data" / master)
    files = []
    for name in NAMES:
        for f in (OUT / name).glob("*.es?"):
            shutil.copyfile(f, stage / f.name)
            files.append(f.name)
    dump = next((GAME / "TOOLS").glob("+tools-SSEEdit*/**/SSEDump64.exe"))
    failures = []
    for target in files:
        log = subprocess.run(
            [dump, "-check", "-l:English", f"-d:{stage}\\", target],
            cwd=stage,
            capture_output=True,
            timeout=50,
        )
        (OUT / (target + ".err")).write_bytes(log.stderr)
        (OUT / (target + ".out")).write_bytes(log.stdout)
        print(target, log.returncode, len(log.stdout), flush=True)
        if log.returncode or log.stdout.strip() or b"All Done." not in log.stderr:
            failures.append(target)
    assert not failures, failures


if __name__ == "__main__":
    audit()
