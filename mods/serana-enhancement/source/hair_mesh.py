"""Merge RaceMenu headparts as one skinned slot-31 wearable, no FaceGen edits."""

import struct as st
from hairlab import Mesh
from build import p, u

NODE = b"NiNode"
SKINS = (b"BSDismemberSkinInstance", b"NiSkinInstance")
SHAPES = (b"NiTriShape", b"BSTriShape", b"BSDynamicTriShape")


def parse(raw):
    # The same block header layout is used for SG's stream 83 and SSE stream 100.
    pos = raw.index(b"\n") + 14
    version = u(raw, pos)
    assert version in (83, 100)
    m = Mesh(raw[:pos] + p(100) + raw[pos + 4 :])
    m.prefix = raw[: len(m.prefix)]
    assert m.encode() == raw
    return m


def patch(blob, offset, value):
    return blob[:offset] + p(value) + blob[offset + 4 :]


def indices(blob, start, number):
    return [u(blob, start + 4 * i) for i in range(number)]


def combine(meshes):
    first = meshes[0]
    nodes = {}
    names = []
    types = []
    blocks = []
    children = {}
    for part, m in enumerate(meshes):
        assert m.types[0] == NODE and m.prefix[52:56] == first.prefix[52:56]
        refs = {}
        for i, (t, b) in enumerate(zip(m.types, m.blocks)):
            if t == NODE:
                key = m.names[u(b)] if i else None
                if key in nodes:
                    refs[i] = nodes[key]
                    continue
                nodes[key] = len(blocks)
            refs[i] = len(blocks)
            types.append(t)
            blocks.append(None)

        for i, (t, b) in enumerate(zip(m.types, m.blocks)):
            idx = refs[i]
            extra = u(b, 4) if t == NODE else 0
            if t == NODE:
                offset = 72 + extra * 4
                assert len(b) == offset + 8 + u(b, offset) * 4 and u(b, len(b) - 4) == 0
                links = children.setdefault(idx, [])
                for child in indices(b, offset + 4, u(b, offset)):
                    if refs[child] not in links:
                        links.append(refs[child])
                if blocks[idx] is not None:
                    assert not extra
                    continue
                b = b[:offset]
            if t == NODE or t in SHAPES:
                assert u(b, 8 + extra * 4) == 0xFFFFFFFF and u(b, 4) == extra
                name = m.names[u(b)]
                if part and t in SHAPES and name in names:
                    name += f"_layer{part}".encode()
                b = patch(b, 0, len(names))
                names.append(name)
                offsets = list(range(8, 8 + extra * 4, 4))
                if t == b"NiTriShape":
                    assert len(b) == 97
                    offsets = [72, 76, 89, 93]
                elif t in SHAPES:
                    offsets = [88, 92, 96]
            elif t in SKINS:
                count = u(b, 12)
                offsets = [0, 4, 8] + list(range(16, 16 + 4 * count, 4))
                if t == SKINS[0]:
                    pos = 16 + 4 * count
                    assert len(b) == pos + 4 + 4 * u(b, pos)
                    for j in range(pos + 6, len(b), 4):
                        b = b[:j] + st.pack("<H", 31) + b[j + 2 :]
            elif t == b"BSLightingShaderProperty":
                assert u(b, 4) == 0xFFFFFFFF and u(b, 8) == 0 and u(b, 12) == 0xFFFFFFFF
                offsets = [40]
            elif t == b"NiStringExtraData":
                offsets = []
                for pos in (0, 4):
                    name = m.names[u(b, pos)]
                    b = patch(b, pos, len(names))
                    names.append(name)
            else:
                assert t in (
                    b"NiTriShapeData",
                    b"BSShaderTextureSet",
                    b"NiAlphaProperty",
                    b"NiSkinData",
                    b"NiSkinPartition",
                ), t
                offsets = []
            for offset in offsets:
                if u(b, offset) != 0xFFFFFFFF:
                    b = patch(b, offset, refs[u(b, offset)])
            blocks[idx] = b
    for i, links in children.items():
        blocks[i] += p(len(links)) + b"".join(map(p, links)) + p(0)
    for i, t in enumerate(types):
        if t == b"BSDynamicTriShape":
            # Pack dynamic float4 positions into the SSE partition's interleaved
            # vertex buffer, including its tangent W. Preserve all weights/UVs.
            shape = blocks[i]
            j = u(blocks[u(shape, 88)], 4)
            skin = blocks[j]
            desc = skin[12:20]
            mapped = {
                bytes.fromhex("4600213000a04500"): bytes.fromhex("0a04657000b00500"),
                bytes.fromhex("4700214300a04700"): bytes.fromhex("0b04658700b00700"),
            }[desc]
            count = st.unpack_from("<H", shape, 110)[0]
            stride = u(skin, 8)
            assert (
                shape[100:108] == desc
                and u(shape, 120) == count * 16 == len(shape) - 124
            )
            assert u(skin, 4) == count * stride and u(shape, 112) == 0
            tail = skin[20 + count * stride :]
            assert tail.count(desc) == u(skin)
            vertices = b"".join(
                shape[124 + 16 * n : 140 + 16 * n]
                + skin[20 + stride * n : 20 + stride * (n + 1)]
                for n in range(count)
            )
            blocks[j] = (
                skin[:4]
                + p(len(vertices))
                + p(stride + 16)
                + mapped
                + vertices
                + tail.replace(desc, mapped)
            )
            blocks[i] = shape[:100] + mapped + bytes(12)
            types[i] = b"BSTriShape"
    start = first.prefix.index(b"\n") + 1
    off = start + 17
    for _ in range(3):
        off += first.prefix[off] + 1
    table = list(dict.fromkeys(types))
    first.prefix = (
        first.prefix[: start + 9]
        + p(len(types))
        + first.prefix[start + 13 : off]
        + st.pack("<H", len(table))
        + b"".join(p(len(x)) + x for x in table)
        + b"".join(st.pack("<H", table.index(x)) for x in types)
    )
    first.names = names
    first.blocks = blocks
    first.types = types
    assert first.footer == p(1) + p(0)
    return first.encode()
