"""Run in Blender with PyNifly to check the shipped tabletop meshes."""

from pathlib import Path

from io_scene_nifly.pyn.pynifly import NifFile

build = Path(__file__).resolve().parents[1] / "build"
meshes = list((build / "college/package-1.1.0/meshes/BSCollege").glob("*.nif"))
assert len(meshes) == 5
for path in meshes:
    f = NifFile(str(path))
    assert f.game == "SKYRIMSE" and f.shapes
    for part in f.shapes:
        assert len(part.verts) == 3 * len(part.tris)
        assert all(max(t) < len(part.verts) for t in part.tris)
        for texture in part.textures.values():
            if texture:
                assert (build / "home/data-2.6.1" / texture).is_file(), texture
    print(path.name, len(f.shapes))
