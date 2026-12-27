"""Render the exported game geometry, using only the shipped fabric maps."""

from math import pi
from pathlib import Path

import bpy
from io_scene_nifly.pyn.pynifly import NifFile
from mathutils import Vector

base = Path(__file__).resolve().parent / "build"
root = base / "Rose"
file = NifFile(str(root / "meshes/Atelier/Rose/ThornQueen.nif"))
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 8
scene.cycles.use_denoising = True
scene.render.resolution_x = 1340
scene.render.resolution_y = 1040
scene.world = bpy.data.worlds.new("Studio")
scene.world.color = (0.103, 0.107, 0.12)
for x, y, z, w in [
    (70, 128, 163, 435000),
    (-138, 63, 90, 265000),
    (50, -96, 148, 670000),
    (-35, 99, 29, 108000),
]:
    bpy.ops.object.light_add(type="AREA", location=(x, y, z))
    l = bpy.context.object
    l.data.energy = w
    l.data.size = 82
    l.rotation_euler = (
        (Vector((0, 0, 62)) - l.location).to_track_quat("-Z", "Y").to_euler()
    )
for s in file.shapes:
    me = bpy.data.meshes.new(s.name)
    me.from_pydata(s.verts, [], s.tris)
    layer = me.uv_layers.new()
    uv = s.uvs
    for loop in me.loops:
        u, v = uv[loop.vertex_index]
        layer.data[loop.index].uv = u, 1 - v
    for poly in me.polygons:
        poly.use_smooth = True
    m = bpy.data.materials.new(s.name)
    me.materials.append(m)
    m.use_nodes = True
    tree = m.node_tree
    bs = tree.nodes.get("Principled BSDF")
    im = tree.nodes.new("ShaderNodeTexImage")
    im.image = bpy.data.images.load(str(root / s.textures["Diffuse"]))
    tree.links.new(im.outputs[0], bs.inputs["Base Color"])
    bs.inputs["Metallic"].default_value = 0.63 if s.name == "RQ_Gold" else 0.06
    bs.inputs["Roughness"].default_value = (
        0.32 if s.name in ("RQ_Gold", "RQ_Ruby") else 0.67
    )
    for x, angle in [(42, 0), (-42, pi)]:
        o = bpy.data.objects.new(s.name, me)
        scene.collection.objects.link(o)
        o.location.x = x
        o.rotation_euler.z = angle
bpy.ops.object.camera_add(location=(0, 480, 86))
cam = bpy.context.object
scene.camera = cam
cam.data.type = "ORTHO"
cam.data.ortho_scale = 174
cam.rotation_euler = (
    (Vector((0, 0, 61)) - cam.location).to_track_quat("-Z", "Y").to_euler()
)
scene.render.filepath = str(base / "ThornQueen.png")
bpy.ops.render.render(write_still=True)
