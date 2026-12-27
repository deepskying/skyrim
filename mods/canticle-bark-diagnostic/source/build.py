"""Compile and package the two diagnostic overrides; do not edit MO2 or saves."""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
VERSION = "0.2.0"
NAMES = ("CanticleBarkLog", "DLC1VQ06AncestorTreeActivator", "DLC1VQ06BarkScript")


def build(game_root):
    ck = game_root / "TOOLS/+creation kit"
    source = ROOT / "source/papyrus"
    scripts = ROOT / "build/release/Scripts"
    scripts.mkdir(parents=True, exist_ok=True)
    util_sources = list((game_root / "MO2/mods").glob("*PapyrusUtil*/Source/Scripts/MiscUtil.psc"))
    if len(util_sources) != 1:
        raise ValueError("Expected one installed PapyrusUtil source dependency")
    includes = ";".join(map(str, (source, game_root / "SkyrimSE/Data/source/scripts", ck / "Data/Source/Scripts", util_sources[0].parent)))
    for name in NAMES:
        result = subprocess.run([
            str(ck / "Papyrus Compiler/PapyrusCompiler.exe"), name,
            "-i=" + includes, "-o=" + str(scripts),
            "-f=" + str(ck / "Data/Source/Scripts/TESV_Papyrus_Flags.flg"),
        ], capture_output=True)
        print((result.stdout + result.stderr).decode("utf-8", errors="replace"))
        result.check_returncode()
        raw = (scripts / (name + ".pex")).read_bytes()
        if raw[:4] != bytes.fromhex("fa57c0de"):
            raise ValueError("Invalid PEX: " + name)
    package = ROOT / f"packaging/CanticleBarkDiagnostic-{VERSION}.zip"
    package.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED) as archive:
        for name in NAMES:
            archive.write(scripts / (name + ".pex"), "Scripts/" + name + ".pex")
            archive.write(source / (name + ".psc"), "Source/Scripts/" + name + ".psc")
        archive.write(ROOT / "README.md", "README.md")
    with zipfile.ZipFile(package) as archive:
        if archive.testzip() is not None or len(archive.namelist()) != len(NAMES) * 2 + 1:
            raise ValueError("Package verification failed")
        for name in NAMES:
            if archive.read("Scripts/" + name + ".pex") != (scripts / (name + ".pex")).read_bytes():
                raise ValueError("Packaged PEX mismatch: " + name)
    manifest = {"version": VERSION, "package": str(package), "sha256": hashlib.sha256(package.read_bytes()).hexdigest(),
                "scripts": {name: hashlib.sha256((scripts / (name + ".pex")).read_bytes()).hexdigest() for name in NAMES}}
    (ROOT / "build/manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print(json.dumps(manifest, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--game-root", type=Path, default=Path("C:/Users/linos/Desktop/games/+skyrim"))
    build(parser.parse_args().game_root)
