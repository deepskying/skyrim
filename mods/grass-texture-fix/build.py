"""Build a loose texture fallback mod from the installed BIOMES resources."""

import argparse
from pathlib import Path


NAME = "草地材质修复-Grass Texture Fix"
GRASS = Path("textures/landscape/grass")
ATLASES = (
    "qheqG_4K_Albedo_atlas.dds",
    "tjyndcfna_4K_Albedo_atlas.dds",
    "vkmofctha_8K_Albedo_testatlas.dds",
    "vlkhcbxia_8K_Albedo_atlas.dds",
    "vlqkdeaja_8K_Albedo_atlas.dds",
)
# Only variants missing from the installed libraries and referenced by plugins.
VARIANTS = {
    "AegopodiumDrJ": ("Y",),
    "AegopodiumFlowerDrJ": ("D", "R", "Y"),
    "FernBrackenDrJ": ("R",),
    "IcelandicGrassDrJ": ("D", "Sn"),
    "SanguisorbaDrJ": ("R", "Y"),
    "SphagnumDrJ": ("D", "R", "Y"),
}


def mappings():
    for atlas in ATLASES:
        yield atlas, Path("textures/FloraOrientalis") / atlas
    for base, suffixes in VARIANTS.items():
        for suffix in suffixes:
            yield f"{base}.dds", GRASS / f"{base}_{suffix}.dds"


def build(resources: Path, output: Path, verify: bool):
    pairs = [(resources / GRASS / src, output / dst) for src, dst in mappings()]
    for src, dst in pairs:
        with src.open("rb") as stream:
            header = stream.read(128)
        if len(header) != 128 or header[:8] != b"DDS |\0\0\0":
            raise ValueError(f"Invalid DDS header in {src}")
        if verify or dst.exists():
            if dst.read_bytes() != src.read_bytes():
                raise ValueError(f"Unexpected texture at {dst}")
    if not verify:
        for src, dst in pairs:
            if not dst.exists():
                dst.parent.mkdir(parents=True, exist_ok=True)
                with dst.open("xb") as stream:
                    stream.write(src.read_bytes())
    print(f"{'Verified' if verify else 'Built'} {len(pairs)} textures in {output}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mods", type=Path, help="MO2 mods directory")
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    resources, = args.mods.glob("*BIOMES 1 - Resources")
    build(resources, args.mods / NAME, args.verify)
