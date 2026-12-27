import re
from pathlib import Path

root = next(
    (Path.home() / "Desktop/games/+skyrim/MO2/mods").glob(
        "*Luxury Collection for CBBE*"
    )
)
shoes = sorted(
    (
        p
        for p in root.glob("meshes/**/*_1.nif")
        if re.search("shoe|boot|heel|sandal", p.name, re.I)
    ),
    key=lambda p: p.name.lower(),
)
import sys

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from catalog import LUX
from io_scene_nifly.pyn.pynifly import NifFile
from mathutils import Vector

base = Path(__file__).resolve().parent / "build"
selected = "--selected" in sys.argv
if selected:
    root = base / "release/Atelier-1.0.0"
    shoes = [root / "meshes/Atelier/Lux" / (k + "_1.nif") for k in LUX]
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.samples = 4
sc.cycles.use_denoising = True
sc.render.resolution_x = 1550
sc.render.resolution_y = 1010
sc.world = bpy.data.worlds.new("Studio")
sc.world.color = (0.095, 0.105, 0.14)
for x, y, z, p in [
    (-120, -170, 180, 920000),
    (140, 80, 150, 1000000),
    (160, -100, 60, 320000),
]:
    bpy.ops.object.light_add(type="AREA", location=(x, y, z))
    o = bpy.context.object
    o.data.energy = p
    o.data.size = 130
    o.rotation_euler = (
        (Vector((0, 0, 0)) - o.location).to_track_quat("-Z", "Y").to_euler()
    )
import math

if selected:
    sc.render.resolution_x = 1230
    sc.render.resolution_y = 510
for i, path in enumerate(shoes):
    x = (i % 5 - 2) * 80
    h = (1 - i // 5) * 87
    if selected:
        x, h = (i - 1) * 80, 0
    bpy.ops.object.text_add(location=(x, -21, h - 36), rotation=(math.pi / 2, 0, 0))
    label = bpy.context.object.data
    label.body = (
        (list(LUX.values())[i][0][-2:] if selected else f"{i + 1:02}")
        + "   "
        + path.stem[:-2]
    )
    label.align_x = "CENTER"
    label.size = 5.7
    f = NifFile(str(path))
    parts = [
        s
        for s in f.shapes
        if s.name != "Feet"
        and s.textures.get("Diffuse")
        and "actors" not in s.textures["Diffuse"].lower()
    ]
    lo = min(v[2] for s in parts for v in s.verts)
    hi = max(v[2] for s in parts for v in s.verts)
    scale = min(1.95, 65 / (hi - lo))
    for s in parts:
        tex = s.textures["Diffuse"]
        me = bpy.data.meshes.new(s.name)
        me.from_pydata(s.verts, [], s.tris)
        ob = bpy.data.objects.new(s.name, me)
        sc.collection.objects.link(ob)
        ob.location = (x, 0, h + 5 - scale * (hi + lo) / 2)
        ob.scale = (scale,) * 3
        ob.rotation_euler.z = 2.12
        uv = me.uv_layers.new()
        coords = s.uvs
        for l in me.loops:
            a, b = coords[l.vertex_index]
            uv.data[l.index].uv = (a, 1 - b)
        m = bpy.data.materials.new(s.name)
        me.materials.append(m)
        m.use_nodes = True
        tree = m.node_tree
        bs = tree.nodes.get("Principled BSDF")
        im = tree.nodes.new("ShaderNodeTexImage")
        if not (root / tex).is_file():
            continue
        im.image = bpy.data.images.load(str(root / tex), check_existing=True)
        tree.links.new(im.outputs[0], bs.inputs["Base Color"])
        if s.alpha_property:
            tree.links.new(im.outputs[1], bs.inputs["Alpha"])
        else:
            im.image.alpha_mode = "NONE"
        for poly in me.polygons:
            poly.use_smooth = True
bpy.ops.object.camera_add()
cam = bpy.context.object
sc.camera = cam
cam.data.type = "ORTHO"
cam.data.ortho_scale = 240 if selected else 400
cam.location = (0, -800, 84)
cam.rotation_euler = (
    (Vector((0, 0, 0)) - cam.location).to_track_quat("-Z", "Y").to_euler()
)
sc.render.filepath = str(base / ("selected.png" if selected else "lux.png"))
bpy.ops.render.render(write_still=True)
