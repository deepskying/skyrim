"""Render the actual game meshes with Blender and PyNifly, without skin or collision helpers."""

from pathlib import Path

import bpy
from io_scene_nifly.pyn.pynifly import NifFile
from mathutils import Vector

base = Path(__file__).resolve().parent / "build"
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.samples = 7
sc.cycles.use_denoising = True
sc.render.resolution_x = 1550
sc.render.resolution_y = 580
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
        (Vector((0, 0, 60)) - o.location).to_track_quat("-Z", "Y").to_euler()
    )
root = base / "release" / "Atelier-1.0.0"
for x, num in [(-153, "Frost"), (-62, "Aurora"), (25, "Raven"), (128, "Eclipse")]:
    paths = [
        p
        for p in (root / "meshes/Atelier" / num).glob("*.nif")
        if not p.stem.endswith("_0")
    ]
    for path in paths:
        f = NifFile(str(path))
        assert f.game == "SKYRIMSE"
        for s in f.shapes:
            tex = s.textures.get("Diffuse")
            if not tex or num not in tex or tex.endswith("_1.dds"):
                continue
            assert (root / tex).is_file()
            me = bpy.data.meshes.new(s.name)
            me.from_pydata(s.verts, [], s.tris)
            ob = bpy.data.objects.new(s.name, me)
            sc.collection.objects.link(ob)
            ob.location.x = x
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
            im.image = bpy.data.images.load(str(root / tex), check_existing=False)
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
cam.data.ortho_scale = 430
for tag, y in [("front", 500), ("back", -500)]:
    for obj in sc.objects:
        if obj.type == "MESH":
            obj.location.x = -obj.location.x
    cam.location = (-5, y, 85)
    cam.rotation_euler = (
        (Vector((-5, 0, 56)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    )
    sc.render.filepath = str(base / (tag + ".png"))
    bpy.ops.render.render(write_still=True)
