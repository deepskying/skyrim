"""Read the built NIFs with PyNifly and render the exterior in Blender background mode."""

import sys
from pathlib import Path

import bpy
from io_scene_nifly.pyn.pynifly import NifFile
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).parent))
from math import radians

from geometry import glow, palette
from ward import stones

root = Path(__file__).resolve().parents[1] / "build/home"
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 10
scene.cycles.use_denoising = True
scene.render.resolution_x = 1080
scene.render.resolution_y = 700


def material(key, col):
    m = bpy.data.materials.new(key)
    m.use_nodes = True
    p = m.node_tree.nodes.get("Principled BSDF")
    c = [(x / 255) ** 2.2 for x in col] + [1]
    p.inputs["Base Color"].default_value = c
    p.inputs["Roughness"].default_value = 0.73
    if key in glow:
        p.inputs["Emission Color"].default_value = c
        p.inputs["Emission Strength"].default_value = glow[key] * 2
    return m


assets = (
    Path(sys.argv[sys.argv.index("--") + 1]).resolve()
    if "--" in sys.argv
    else root / "data-2.5.1"
)
for path in (assets / "meshes/BSHome").glob("*.nif"):
    f = NifFile(str(path))
    assert f.game == "SKYRIMSE"
    for s in f.shapes:
        print(
            path.name, s.name, len(s.tris), s.shader.properties.Shader_Type, flush=True
        )
        assert len(s.verts) == 3 * len(s.tris) and all(
            max(t) < len(s.verts) for t in s.tris
        )
        assert all((assets / p).exists() for p in s.textures.values() if p)
        if path.stem not in ("Cottage", "WatchStone", "LifeRune", "Canopy"):
            continue
        me = bpy.data.meshes.new(s.name)
        me.from_pydata([tuple(x * 0.01 for x in v) for v in s.verts], [], s.tris)
        me.update()
        o = bpy.data.objects.new(s.name, me)
        scene.collection.objects.link(o)
        o.data.materials.append(material(s.name, palette[s.name]))
        if path.stem in ("WatchStone", "LifeRune"):
            for i, (x, y, z) in enumerate(stones):
                ob = o if i == 0 else o.copy()
                if i:
                    scene.collection.objects.link(ob)
                ob.location = (x * 0.01, y * 0.01, z * 0.01)
                ob.rotation_euler.z = radians((0, 90, 180, 180, 270, 0)[i])
            continue
        if path.stem == "Canopy":
            continue
        bevel = o.modifiers.new("Hand cut", "BEVEL")
        bevel.width = 0.008
        bevel.segments = 2


def block(xyz, dims, color):
    bpy.ops.mesh.primitive_cube_add(size=1, location=xyz)
    bpy.context.object.dimensions = dims
    bpy.context.object.data.materials.append(material("block", color))


block((0, 0, -0.19), (55, 55, 0.35), (96, 106, 93))
# Represent the uneven footings on the studio floor.
for x, y, z in stones:
    if z > 16:
        block(
            (x * 0.01, y * 0.01, (z - 16) * 0.005),
            (0.77, 0.73, (z - 16) * 0.01),
            (65, 77, 81),
        )
block((0, -4.1, 0.88), (0.98, 0.08, 1.76), (70, 43, 30))
for j in range(6):
    block((-0.4 + j * 0.16, -4.15, 0.88), (0.15, 0.03, 1.74), (104, 62, 35))
for h in [0.3, 1.45]:
    block((0, -4.18, h), (0.95, 0.03, 0.07), (42, 43, 46))
scene.world = bpy.data.worlds.new("Dusk")
scene.world.color = (0.36, 0.43, 0.61)
bpy.ops.object.light_add(type="SUN", rotation=(0.8, -0.55, -0.3))
bpy.context.object.data.energy = 2.4
for x in (-2.4, 2.4, 0.77):
    bpy.ops.object.light_add(type="POINT", location=(x, -4.85, 1.63))
    a = bpy.context.object.data
    a.color = (1, 0.46, 0.18)
    a.energy = 125
    a.shadow_soft_size = 0.46
bpy.ops.object.camera_add(location=(9, -24, 10))
cam = scene.camera = bpy.context.object
cam.data.lens = 36
cam.rotation_euler = (
    (Vector((0, 0, 3.3)) - cam.location).to_track_quat("-Z", "Y").to_euler()
)
scene.render.filepath = str(root / "Ward.png")
bpy.ops.render.render(write_still=True)
