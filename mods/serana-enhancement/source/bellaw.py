"""Import the specific local Bellaw SSE mesh as NPC hair, never as an armor addon."""

import struct as st
import xml.etree.ElementTree as ET
from build import p, u

MODEL = r"yundao_hdt\hair\bellaw.nif"
XML = r"yundao_hdt\hair\bella.xml"
PARTS = {
    "555": "SNBellawCollision",
    "newsea sims2 hair yu1": "SNBellawFront",
    "newsea sims2 hair yu2": "SNBellawBack",
    "VirtualGround": "SNBellawGround",
    "unbp": "SNBellawBody",
    "hand": "SNBellawHands",
}
NONE = 0xFFFFFFFF


def sized(b):
    return p(len(b)) + b


def words(values):
    return b"".join(p(i) for i in values)


class Mesh:
    """Block and string tables for the two known SSE stream-100 inputs."""

    def __init__(self, data):
        i = data.index(b"\n") + 1
        version, endian, user, count, stream = st.unpack_from("<IBIII", data, i)
        assert (version, endian, user, stream) == (0x14020007, 1, 12, 100)
        self.count_at = i + 9
        i += 17
        for _ in range(3):
            i += 1 + data[i]
        self.header = data[:i]

        def read():
            nonlocal i
            size = u(data, i)
            i += 4 + size
            return data[i - size : i]

        nt = st.unpack_from("<H", data, i)[0]
        i += 2
        self.types = [read() for _ in range(nt)]
        indices = st.unpack_from(f"<{count}H", data, i)
        i += count * 2
        lengths = st.unpack_from(f"<{count}I", data, i)
        i += count * 4
        n = u(data, i)
        i += 8
        self.strings = [read() for _ in range(n)]
        assert u(data, i) == 0
        i += 4
        self.blocks = []
        for index, length in zip(indices, lengths):
            self.blocks.append((self.types[index], data[i : i + length]))
            i += length
        assert data[i:] == p(1) + p(0)

    def save(self):
        for kind, _ in self.blocks:
            if kind not in self.types:
                self.types.append(kind)
        pos = self.count_at
        return b"".join(
            [
                self.header[:pos],
                p(len(self.blocks)),
                self.header[pos + 4 :],
                st.pack("<H", len(self.types)),
                b"".join(map(sized, self.types)),
                b"".join(st.pack("<H", self.types.index(t)) for t, _ in self.blocks),
                words(len(b) for _, b in self.blocks),
                p(len(self.strings)),
                p(max(map(len, self.strings))),
                b"".join(map(sized, self.strings)),
                p(0),
                b"".join(b for _, b in self.blocks),
                p(1),
                p(0),
            ]
        )

    def names(self, kind):
        return {
            self.strings[u(b)].decode(): i
            for i, (t, b) in enumerate(self.blocks)
            if t == kind
        }


def physics(blob, bones):
    # The upstream XML is shared with longer hair variants. Drop only references
    # to absent bones and the absent 'head' collision surface.
    root = ET.fromstring(blob)
    for parent in root.iter():
        for x in list(parent):
            if x.tag.endswith("-shape"):
                name = x.attrib["name"]
                if name == "head":
                    parent.remove(x)
                else:
                    x.set("name", PARTS[name])
                continue
            if x.tag == "bone" and x.attrib["name"] not in bones:
                assert x.attrib["name"] in ("dd2 8", "dd6 8")
                parent.remove(x)
            elif any(
                v not in bones
                for k, v in x.attrib.items()
                if k in ("bone", "bodyA", "bodyB")
            ):
                assert x.tag in ("weight-threshold", "generic-constraint")
                parent.remove(x)
    return ET.tostring(root, encoding="utf-8", xml_declaration=True)


def children(b):
    assert u(b, 4) == 0 and u(b, 8) == NONE and u(b, 68) == NONE
    n = u(b, 72)
    assert len(b) == 80 + 4 * n and u(b, len(b) - 4) == 0
    return list(st.unpack_from(f"<{n}I", b, 76))


def node(b, kids):
    return b[:72] + p(len(kids)) + words(kids) + p(0)


# SSE FaceGen keeps position and bitangent X in the dynamic vertex stream.
# UV, normal, tangent, blend weights and indices stay in the skin partition.
STATIC = bytes.fromhex("0a04657000b00500")
DYNAMIC = bytes.fromhex("4600213000a04500")


def dynamic_face(mesh, index):
    kind, shape = mesh.blocks[index]
    assert kind == b"BSTriShape" and shape[100:108] == STATIC
    assert shape[108:] == bytes(12)
    skin = mesh.blocks[u(shape, 88)][1]
    partition = u(skin, 4)
    kind, data = mesh.blocks[partition]
    assert kind == b"NiSkinPartition" and data[12:20] == STATIC
    count, rem = divmod(u(data, 4), 40)
    assert u(data, 8) == 40 and not rem and 0 < count <= 65535
    end = 20 + 40 * count
    vertices = range(20, end, 40)
    positions = b"".join(data[i : i + 16] for i in vertices)
    attributes = b"".join(data[i + 16 : i + 40] for i in vertices)
    # Each subpartition repeats the descriptor before its true triangle list.
    partitions = data[end:]
    assert partitions.count(STATIC) == u(data)
    mesh.blocks[partition] = (
        kind,
        data[:4]
        + p(len(attributes))
        + p(24)
        + DYNAMIC
        + attributes
        + partitions.replace(STATIC, DYNAMIC),
    )
    mesh.blocks[index] = (
        b"BSDynamicTriShape",
        shape[:100]
        + DYNAMIC
        + st.pack("<HHIII", 0, count, 0, 0, len(positions))
        + positions,
    )


def import_hair(model, face, xml):
    hair = Mesh(model)
    head = Mesh(face)
    assert hair.names(b"BSTriShape").keys() == PARTS.keys()
    assert head.names(b"NiNode") == {
        "NPC Head [Head]": 1,
        "NPC Spine2 [Spn2]": 2,
        "BSFaceGenNiNodeSkinned": 3,
    }
    assert hair.blocks[1][0] == b"NiStringExtraData"
    assert hair.strings[u(hair.blocks[1][1])] == b"HDT Skinned Mesh Physics Object"
    hair.strings = [PARTS.get(s.decode(), s.decode()).encode() for s in hair.strings]
    bones = hair.names(b"NiNode")
    xml = physics(xml, bones)
    # The hand collider has a glove partition in the wearable source. Retain
    # its weights and partition data, discarding the equipment slot metadata.
    for i, (t, b) in enumerate(hair.blocks):
        if t == b"BSDismemberSkinInstance":
            assert len(b) == 24 + 4 * u(b, 12)
            hair.blocks[i] = (b"NiSkinInstance", b[:-8])

    # Use the existing FaceGen head and spine transforms, without introducing
    # duplicate bones. Hair strands keep their original local transforms.
    shared = {bones["NPC Head [Head]"]: 1, bones["NPC Spine2 [Spn2]"]: 2}
    # The original wearable exports a full body skeleton. Only include bones
    # required by skin weights, colliders and constraints in the NPC face.
    keep = {
        bones[v]
        for x in ET.fromstring(xml).iter()
        for v in x.attrib.values()
        if v in bones
    }
    for t, b in hair.blocks:
        if t == b"NiSkinInstance":
            keep.update(st.unpack_from(f"<{u(b,12)}I", b, 16))

    def needed(i):
        if i in shared:
            return False
        descendants = [needed(j) for j in children(hair.blocks[i][1])]
        if any(descendants):
            keep.add(i)
        return i in keep

    for i in [*shared, bones["NPC Root [Root]"]]:
        for j in children(hair.blocks[i][1]):
            needed(j)
    keep.add(bones["NPC Root [Root]"])
    mapping = {0: 3, **shared}
    for i in range(1, len(hair.blocks)):
        if i not in shared and (hair.blocks[i][0] != b"NiNode" or i in keep):
            mapping[i] = len(head.blocks)
            head.blocks.append(None)
    offset = len(head.strings)
    head.strings.extend(hair.strings)

    def ref(i):
        return NONE if i == NONE else mapping[i]

    def kids(b):
        return [ref(j) for j in children(b) if j not in shared and j in mapping]

    def append(i, extra):
        t, b = head.blocks[i]
        head.blocks[i] = (t, node(b, children(b) + extra))

    for src, dst in shared.items():
        append(dst, kids(hair.blocks[src][1]))
    root = hair.blocks[0][1]
    assert u(root, 4) == 1 and u(root, 8) == 1
    roots = children(root[:4] + p(0) + root[12:])
    append(0, [ref(i) for i in roots if hair.blocks[i][0] == b"NiNode"])
    append(3, [ref(i) for i in roots if hair.blocks[i][0] == b"BSTriShape"])
    t, b = head.blocks[3]
    head.blocks[3] = (t, b[:4] + p(1) + p(ref(1)) + b[8:])
    for i, (t, b) in enumerate(hair.blocks):
        if i == 0 or i in shared or i not in mapping:
            continue
        if t == b"NiNode":
            b = p(offset + u(b)) + node(b, kids(b))[4:]
        elif t == b"NiStringExtraData":
            b = p(offset + u(b)) + p(offset + u(b, 4))
        elif t == b"BSTriShape":
            assert len(b) == 120 and u(b, 4) == 0 and u(b, 8) == u(b, 68) == NONE
            b = (
                p(offset + u(b))
                + b[4:88]
                + words(ref(u(b, j)) for j in (88, 92, 96))
                + b[100:]
            )
        elif t == b"NiSkinInstance":
            assert len(b) == 16 + 4 * u(b, 12) and u(b, 8) == 0
            b = words(ref(u(b, j)) if j != 12 else u(b, j) for j in range(0, len(b), 4))
        elif t == b"BSLightingShaderProperty":
            assert u(b, 4) == u(b, 12) == NONE and u(b, 8) == 0
            b = b[:40] + p(ref(u(b, 40))) + b[44:]
        elif t == b"NiAlphaProperty":
            assert u(b) == u(b, 8) == NONE and u(b, 4) == 0
        else:
            assert t in (b"NiSkinData", b"NiSkinPartition", b"BSShaderTextureSet"), t
        head.blocks[ref(i)] = (t, b)
    for index in head.names(b"BSTriShape").values():
        dynamic_face(head, index)
    return hair.save(), head.save(), xml


def check(model, face, xml, private):
    """Verify the packaged FaceGen tree against the independent HDPT mesh."""
    physics_root = ET.fromstring(xml)
    expected = set(PARTS.values())
    assert {
        x.attrib["name"] for x in physics_root.iter() if x.tag.endswith("-shape")
    } == expected - {"SNBellawFront", "SNBellawBack"}
    for blob, root in ((model, 0), (face, 3)):
        mesh = Mesh(blob)
        blocks = mesh.blocks
        assert mesh.save() == blob
        if root == 0:
            shapes = mesh.names(b"BSTriShape")
            source = mesh
        else:
            assert not mesh.names(b"BSTriShape")
            shapes = {
                k: i
                for k, i in mesh.names(b"BSDynamicTriShape").items()
                if k in expected
            }
        assert shapes.keys() == expected
        bones = mesh.names(b"NiNode")
        assert len(bones) == sum(t == b"NiNode" for t, _ in blocks)
        seen = set()

        def walk(i):
            assert i not in seen
            seen.add(i)
            t, b = blocks[i]
            if t in (b"BSFadeNode", b"NiNode"):
                if i == root:
                    assert u(b, 4) == 1
                    tag, extra = blocks[u(b, 8)]
                    assert tag == b"NiStringExtraData"
                    assert mesh.strings[u(extra)] == b"HDT Skinned Mesh Physics Object"
                    assert (
                        mesh.strings[u(extra, 4)]
                        == ("meshes\\" + private + XML).encode()
                    )
                    b = b[:4] + p(0) + b[12:]
                    assert set(shapes.values()) <= set(children(b))
                for j in children(b):
                    walk(j)
            else:
                assert t in (b"BSTriShape", b"BSDynamicTriShape")

        walk(0)
        assert set(bones.values()) <= seen
        for x in physics_root.iter():
            if x.tag == "bone":
                assert x.attrib["name"] in bones
            for k, v in x.attrib.items():
                if k in ("bodyA", "bodyB", "bone"):
                    assert v in bones
        for name, i in shapes.items():
            b = blocks[i][1]
            t, skin = blocks[u(b, 88)]
            assert t == b"NiSkinInstance" and u(skin, 8) == root
            assert (
                blocks[u(skin)][0] == b"NiSkinData"
                and blocks[u(skin, 4)][0] == b"NiSkinPartition"
            )
            assert u(skin, 12) == u(blocks[u(skin)][1], 52) > 0
            for pos in range(16, len(skin), 4):
                bone = u(skin, pos)
                assert bone in seen and blocks[bone][0] == b"NiNode"
            if root:
                # Round-trip every vertex back to the original Bellaw stream.
                src = source.blocks[source.names(b"BSTriShape")[name]][1]
                instance = source.blocks[u(src, 88)][1]
                orig = source.blocks[u(instance, 4)][1]
                part = blocks[u(skin, 4)][1]
                n = st.unpack_from("<H", b, 110)[0]
                assert b[100:108] == part[12:20] == DYNAMIC
                assert u(b, 120) == len(b) - 124 == 16 * n and u(part, 4) == 24 * n
                assert u(part, 8) == 24 and u(orig, 4) == 40 * n
                assert (
                    b"".join(
                        b[124 + 16 * j : 140 + 16 * j] + part[20 + 24 * j : 44 + 24 * j]
                        for j in range(n)
                    )
                    == orig[20 : 20 + 40 * n]
                )
                assert (
                    part[20 + 24 * n :].replace(DYNAMIC, STATIC) == orig[20 + 40 * n :]
                )
            if name in ("SNBellawFront", "SNBellawBack"):
                t, shader = blocks[u(b, 92)]
                assert (
                    t == b"BSLightingShaderProperty"
                    and blocks[u(b, 96)][0] == b"NiAlphaProperty"
                )
                t, tex = blocks[u(shader, 40)]
                assert t == b"BSShaderTextureSet"
                for suffix in ("bella.dds", "bella_n.dds"):
                    assert (
                        "textures\\" + private + "yundao_hdt\\hair\\" + suffix
                    ).encode() in tex
