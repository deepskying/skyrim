"""Import the specific local Bellaw SSE mesh as NPC hair, never as an armor addon."""

import struct as st
import numpy as np
from build import p, u

MODEL = r"yundao_hdt\hair\bellaw.nif"
PARTS = {
    "newsea sims2 hair yu1": "SNBellawFront",
    "newsea sims2 hair yu2": "SNBellawBack",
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


def triangles(part):
    """Read the original global SSE triangles in draw order, including alpha layers."""
    pos = 20 + u(part, 4)
    indices = []
    for _ in range(u(part)):
        n, t, bones, strips, weights = st.unpack_from("<5H", part, pos)
        assert strips == 0 and weights == 4
        # Bone palette, four presence bytes, map, weights, triangles, indices, flags.
        pos += 10 + 2 * bones + 4 + 22 * n + 6 * t + 2
        assert part[pos : pos + 8] == part[12:20]
        pos += 8
        indices.append(part[pos : pos + 6 * t])
        pos += 6 * t
    assert pos == len(part)
    return b"".join(indices)


def bind(part, head_data):
    assert part[12:20] == STATIC and u(part, 8) == 40
    n = u(part, 4) // 40
    vertices = (
        np.frombuffer(part, dtype="u1", count=n * 40, offset=20).reshape(n, 40).copy()
    )
    xyz = vertices[:, :12].copy().view("<f4")
    # Anchor the crown to Head. Gradually transfer the ends to Spine2 across
    # the neck, matching the two vanilla bones used by Serana's own face.
    weight = np.clip((xyz[:, 2] - 101.0) / 12.0, 0, 1)
    weight = weight * weight * (3 - 2 * weight)
    weights = np.zeros((n, 4), dtype="<f4")
    weights[:, 0] = 1 - weight
    weights[:, 1] = weight
    palette = bytes([0, 1, 0, 0]) * n
    vertices[:, 28:36] = weights.astype("<f2").view("u1")
    vertices[:, 36:40] = [0, 1, 0, 0]
    tri = triangles(part)
    assert np.frombuffer(tri, "<u2").max() < n
    partition = (
        p(1)
        + p(n * 40)
        + p(40)
        + STATIC
        + vertices.tobytes()
        + st.pack("<7H", n, len(tri) // 6, 2, 0, 4, 0, 1)
        + b"\1"
        + np.arange(n, dtype="<u2").tobytes()
        + b"\1"
        + weights.tobytes()
        + b"\1"
        + tri
        + b"\1"
        + palette
        + b"\0\0"
        + STATIC
        + tri
    )
    # Copy each inverse bind transform from the matching FaceGen NiSkinData.
    assert u(head_data, 52) == 2 and head_data[56] == 1
    data = head_data[:57]
    pos = 57
    for i in range(2):
        transform = head_data[pos : pos + 52]
        mat = np.frombuffer(transform, "<f4")
        valid = np.flatnonzero(weights[:, i] > 0)
        pts = xyz[valid] @ mat[:9].reshape(3, 3).T * mat[12] + mat[9:12]
        center = (pts.min(0) + pts.max(0)) * 0.5
        radius = np.linalg.norm(pts - center, axis=1).max() + 0.01
        data += transform + st.pack("<4fH", *center, radius, len(valid))
        data += b"".join(st.pack("<Hf", j, weights[j, i]) for j in valid)
        pos += 70 + 6 * st.unpack_from("<H", head_data, pos + 68)[0]
    assert pos == len(head_data)
    return data, partition


def import_hair(model, face):
    hair = Mesh(model)
    head = Mesh(face)
    assert head.names(b"NiNode") == {
        "NPC Head [Head]": 1,
        "NPC Spine2 [Spn2]": 2,
        "BSFaceGenNiNodeSkinned": 3,
    }
    skin = head.blocks[u(head.blocks[11][1], 88)][1]
    assert skin[8:24] == words([3, 2, 2, 1])
    head_data = head.blocks[u(skin)][1]
    # The standalone HDPT and the baked face use identical bind transforms.
    standalone = Mesh(face)
    standalone.blocks = standalone.blocks[:3]
    standalone.blocks[0] = (b"NiNode", node(standalone.blocks[0][1], [1, 2]))
    for source, name in PARTS.items():
        shape = hair.blocks[hair.names(b"BSTriShape")[source]][1]
        skin = hair.blocks[u(shape, 88)][1]
        data, partition = bind(hair.blocks[u(skin, 4)][1], head_data)
        shader = hair.blocks[u(shape, 92)][1]
        assert u(shader, 4) == u(shader, 12) == NONE and u(shader, 8) == 0
        for mesh, root in ((standalone, 0), (head, 3)):
            i = len(mesh.blocks)
            t, b = mesh.blocks[root]
            mesh.blocks[root] = t, node(b, children(b) + [i])
            mesh.blocks.extend(
                [
                    (
                        b"BSTriShape",
                        p(len(mesh.strings))
                        + shape[4:88]
                        + words([i + 1, i + 4, i + 6])
                        + shape[100:],
                    ),
                    (b"NiSkinInstance", words([i + 2, i + 3, root, 2, 2, 1])),
                    (b"NiSkinData", data),
                    (b"NiSkinPartition", partition),
                    (b"BSLightingShaderProperty", shader[:40] + p(i + 5) + shader[44:]),
                    hair.blocks[u(shader, 40)],
                    hair.blocks[u(shape, 96)],
                ]
            )
            mesh.strings.append(name.encode())
            if root:
                dynamic_face(mesh, i)
    return standalone.save(), head.save()


def check(model, face, private):
    for blob, root in ((model, 0), (face, 3)):
        mesh = Mesh(blob)
        assert mesh.save() == blob
        assert b"HDT Skinned Mesh Physics Object" not in mesh.strings
        blocks = mesh.blocks
        assert mesh.names(b"NiNode")["NPC Head [Head]"] == 1
        assert mesh.names(b"NiNode")["NPC Spine2 [Spn2]"] == 2
        shapes = mesh.names(b"BSDynamicTriShape" if root else b"BSTriShape")
        for name in PARTS.values():
            i = shapes[name]
            assert i in children(blocks[root][1])
            shape = blocks[i][1]
            skin = blocks[u(shape, 88)][1]
            assert skin[8:] == words([root, 2, 2, 1])
            part = blocks[u(skin, 4)][1]
            n = 9602
            stride = 24 if root else 40
            assert u(part) == 1 and u(part, 4) == n * stride and u(part, 8) == stride
            assert part[12:20] == shape[100:108] == (DYNAMIC if root else STATIC)
            if root:
                assert u(shape, 120) == len(shape) - 124 == 16 * n
            verts = np.frombuffer(part, "u1", n * stride, 20).reshape(n, stride)
            weights = verts[:, -12:-4].copy().view("<f2")
            assert np.allclose(weights.sum(axis=1), 1, atol=0.001)
            assert np.all(verts[:, -4:] == [0, 1, 0, 0])
            assert weights[:, 1].min() == 0 and weights[:, 1].max() == 1
            assert len(triangles(part)) == 12991 * 6
            # Reconstruct rest pose from the two actual bind matrices. A valid
            # block reference alone cannot detect swapped bones or a bad pivot.
            stream = shape[124:] if root else verts[:, :16].tobytes()
            xyz = np.frombuffer(stream, "<f4").reshape(n, 4)[:, :3]
            sd = blocks[u(skin)][1]
            rest = np.zeros_like(xyz)
            pos = 57
            for j in range(2):
                bone = blocks[u(skin, 16 + 4 * j)][1]
                tr = np.frombuffer(bone, "<f4", 13, 16)
                bind = np.frombuffer(sd, "<f4", 13, pos)
                local = xyz @ bind[:9].reshape(3, 3).T + bind[9:12]
                world = local @ tr[3:12].reshape(3, 3).T + tr[:3]
                rest += world * weights[:, j, None]
                pos += 70 + 6 * st.unpack_from("<H", sd, pos + 68)[0]
            assert pos == len(sd)
            assert np.linalg.norm(rest - xyz, axis=1).max() < 0.05
            assert np.all(weights[xyz[:, 2] > 120, 1] == 1)
            assert np.all(weights[xyz[:, 2] < 101, 0] == 1)
            shader = blocks[u(shape, 92)][1]
            tex = blocks[u(shader, 40)][1]
            for suffix in ("bella.dds", "bella_n.dds"):
                assert (
                    "textures\\" + private + "yundao_hdt\\hair\\" + suffix
                ).encode() in tex
