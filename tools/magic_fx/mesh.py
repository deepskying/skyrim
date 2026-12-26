"""Single-surface SSE effect mesh writer, based on BingShuang's crystal exporter."""

import math
import struct


def pack(fmt, *values):
    return struct.pack("<" + fmt, *values)


def sized(s):
    return pack("I", len(s)) + s


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def mul(v, k):
    return tuple(x * k for x in v)


def sub(a, b):
    return add(a, mul(b, -1))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y * w - z * v, z * u - x * w, x * v - y * u


def norm(a):
    return mul(a, 1 / math.hypot(*a))


def model(folder, name, material, triangles, tint=(1, 1, 1), power=0.72, opacity=1):
    transparent = opacity < 1

    def node(index, flags):
        return pack(
            "IIiI13fi", index, 0, -1, flags, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, -1
        )

    parts = [
        (
            [tuple(p for p, uv in tri) for tri in triangles],
            [uv for tri in triangles for p, uv in tri],
        )
    ]
    root = (
        node(0, 0x8000E)
        + pack("I", len(parts))
        + b"".join(pack("I", 1 + 3 * i) for i in range(len(parts)))
        + pack("I", 0)
    )
    blocks = [root]
    types = [b"NiNode"]
    strings = [b"Scene Root"]
    for part, (faces, uvs) in enumerate(parts):
        strings.append((folder + name + ("Edge" if part else "")).encode())
        shape_id = len(blocks)
        chunks = []
        for i, (a, b, c) in enumerate(faces):
            normal = norm(cross(sub(b, a), sub(c, a)))
            tangent = norm(sub(b, a))

            ua, ub, uc = uvs[3 * i : 3 * i + 3]
            du, dv = sub(ub, ua)
            eu, ev = sub(uc, ua)
            det = du * ev - dv * eu
            assert abs(det) > 1e-10
            tangent = norm(mul(sub(mul(sub(b, a), ev), mul(sub(c, a), dv)), 1 / det))
            bitangent = mul(cross(normal, tangent), -1 if det < 0 else 1)
            for j, pos in enumerate((a, b, c)):
                vec = (*normal, bitangent[1], *tangent, bitangent[2])
                chunks.append(
                    pack(
                        "4f2e8B",
                        *pos,
                        bitangent[0],
                        *uvs[i * 3 + j],
                        *(round((v + 1) * 127.5) for v in vec),
                    )
                )
        n = len(chunks)
        assert 0 < n < 65536
        data = b"".join(chunks) + pack(f"{n}H", *range(n))
        radius = max(math.hypot(*v) for face in faces for v in face) + 1
        shape = (
            node(part + 1, 0)
            + pack("4fiii", 0, 0, 0, radius, -1, shape_id + 1, 4 if transparent else -1)
            + bytes.fromhex("0704650000b00100")
            + pack("HHI", len(faces), n, len(data))
            + data
        )
        shape += pack("I", 0)  # SSE trailing particle data length

        paths = [
            f"textures\\{folder}\\Magic\\{material}{tag}.dds".encode()
            for tag in ("", "_n", "_g")
        ]
        shader = pack(
            "IiIiII4fI4fI9f",
            2,
            -1,
            0,
            -1,
            0x80400001,
            0x50 if transparent else 0x41,
            0,
            0,
            1,
            1,
            shape_id + 2,
            *tint,
            power,
            3,
            opacity,
            0,
            55,
            1,
            1,
            1,
            0.46,
            0.3,
            2,
        )
        textures = pack("I", 9) + b"".join(sized(s) for s in paths + [b""] * 6)
        blocks.extend((shape, shader, textures))
        types.extend(
            (b"BSTriShape", b"BSLightingShaderProperty", b"BSShaderTextureSet")
        )
    if transparent:
        assert len(parts) == 1
        blocks.append(pack("iIiHB", -1, 0, -1, 0x00ED, 0))
        types.append(b"NiAlphaProperty")
    count = len(blocks)
    unique_types = list(dict.fromkeys(types))
    header = (
        b"Gamebryo File Format, Version 20.2.0.7\n"
        + pack("IBIII", 0x14020007, 1, 12, count, 100)
        + b"\1\0" * 3
    )
    header += (
        pack("H", len(unique_types))
        + b"".join(sized(s) for s in unique_types)
        + pack(
            f"{count}H{count}I",
            *(unique_types.index(t) for t in types),
            *map(len, blocks),
        )
    )
    return (
        header
        + pack("II", len(strings), max(map(len, strings)))
        + b"".join(sized(s) for s in strings)
        + pack("I", 0)
        + b"".join(blocks)
        + pack("II", 1, 0)
    )
