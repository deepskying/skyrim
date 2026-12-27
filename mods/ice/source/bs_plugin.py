"""Compose the BS00 playtest edition from the archived 2.0.3 distribution."""

import struct as st
import subprocess
import zipfile
from collections import defaultdict
from pathlib import Path
from build import fields, sub, z, u, p, records, record, group, LOCAL, DLL, PLUGIN
from bs_voice import ROOT, WORK, LINES, SERANA, pair

GAME = Path.home() / "Desktop/games/+skyrim"
SOURCE = Path(__file__).parent
VERSION = "2.6.0"
BASE = ROOT / "build/BingShuang-2.0.3.zip"
OUTPUT = ROOT / f"build/BingShuang-{VERSION}.zip"
VT = LOCAL + 0xA01
Q = LOCAL + 0xA00
D, I, G, B = [LOCAL + x for x in (0xB00, 0xC00, 0xD00, 0xE00)]
F = LOCAL + 0xF00
VOICE = "Sound/Voice/BingShuang.esp/BSIceVoice"
SERANA_TOPICS = {
    212 if key == 223 else key + 17 if key <= 135 else key - 9 for key in SERANA
}
OBJECTIVES = {
    10: "在黎明守卫堡垒下方的空地与冰霜交谈",
    20: "接下调查幽窟地穴的任务，回堡垒下方的空地找冰霜",
    30: "与冰霜离开黎明峡谷，听听她的请求",
    40: "与冰霜商量是否在她施法活捉吸血鬼时保护她",
    50: "与冰霜探索幽窟地穴，留意她的发现",
    51: "和冰霜谈谈她的母亲",
    52: "与冰霜探索幽窟地穴，观察探知冰晶亮起的铭文圈数",
    60: "与冰霜谈谈石棺里的发现",
    65: "陪冰霜走近瑟拉娜，听她们商量血样和护送的条件",
    66: "冰霜答应了瑟拉娜的条件。与冰霜确认是否同行",
    70: "和冰霜一起护送瑟拉娜，在沃基哈尔城堡正门前稍候",
    71: "等瑟拉娜恢复，听她与冰霜完成血样交接",
    72: "与瑟拉娜会合，和冰霜一起补谈血样的约定",
    75: "冰霜已收好血样。和她商量去见母亲的事",
}


# Leave questions at normal priority. Lower the marked choices below them.
ADVANCE = {
    10,
    12,
    29,
    58,
    64,
    65,
    66,
    68,
    73,
    74,
    75,
    76,
    79,
    117,
    123,
    124,
    217,
    191,
    192,
    198,
    199,
}


def routes():
    result = {}
    for line in (SOURCE / "BS00.txt").read_text("utf8").splitlines():
        i, title, *takes = line.split()
        assert int(i) not in result and takes
        assert all((int(key) in SERANA) == (int(i) in SERANA_TOPICS) for key in takes)
        if int(i) in ADVANCE:
            assert title != "-"
            title = "【继续】" + title
        result[int(i)] = title, list(map(int, takes))
    assert {x for _, ids in result.values() for x in ids} == set(LINES)
    return result


def cond(fn, arg):
    return sub("CTDA", st.pack("<IfIIIIII", 0, 1.0, fn, arg, 0, 0, 0, 0xFFFFFFFF))


def follow():
    master = (GAME / "SkyrimSE/Data/Skyrim.esm").read_bytes()
    i = 24 + u(master, 4)
    while master[i + 8 : i + 12] != b"PACK":
        i += u(master, i + 4)
    a = next(
        body
        for t, j, _, body in records(master, i, i + u(master, i + 4))
        if j == 0x4B037
    )
    assert dict(fields(a))["EDID"] == z("DefaultFollowPlayer")
    return record(
        "PACK",
        F,
        0,
        b"".join(
            sub(k, z("BS00Follow") if k == "EDID" else b"\x01" if k=="CNAM" and v==b"?" else v)
            + (cond(74, G) if k == "PSDT" else b"")
            for k, v in fields(a)
        ),
    )


def npc(blob):
    t, j, f, a = next(records(blob))
    assert t == "NPC_" and j == LOCAL + 0x805 and len(blob) == 24 + len(a)
    result = b""
    for k, v in fields(a):
        if k == "PKID":
            result += sub(k, p(F)) + sub(k, p(0x2AC7B))
            continue
        if k == "VTCK":
            v = p(VT)
        if k == "SPCT":
            assert u(v) == 14
            v = p(6)
        if k == "SPLO" and LOCAL + 0x964 <= u(v) <= LOCAL + 0x96B:
            continue
        result += sub(k, v)
    return record(t, j, f, result)


# SCEN records keyed by first INFO. A new scene can resume at every phase
# without replaying earlier lines, including saves from the old Say dispatcher.
def sequences():
    paths = {}
    for route in (
        (151, 130, 200, 201, 202, 131, 132, 203, 133, 212, 213, 214),
        (204, 205, 206, 207, 208),
        (211, 209, 210),
        (152,),
        (18, 19, 23, 30, 34),
        (57,),
        (94, 34),
        (38,),
        (40,),
        (48,),
        (51,),
        (39,),
        (115,),
        (182,),
        (183,),
    ):
        for pos, n in enumerate(route):
            assert paths.setdefault(n, route[pos:]) == route[pos:]
    # Select the complete handoff before it starts. Scene IDs A10..A8E
    # encode the same three facts as Exchange::sceneOffset.
    for mask in range(8):
        introduced, knows, deferred = mask & 1, mask & 2, mask & 4
        for n in range(136, 151):
            if (
                (n in (147, 148) and mask)
                or (142 <= n <= 146 and mask & 2)
                or (141 <= n <= 149 and mask & 4)
            ):
                continue
            route = []
            cursor = n
            while cursor:
                route.append(cursor)
                cursor = {
                    136: 138,
                    137: 138,
                    139: 140,
                    150: 140,
                    140: 149 if deferred else 141,
                    141: 142 if knows else 144,
                    149: 142 if knows else 144,
                    146: 147 if introduced else 148,
                    147: 0,
                    148: 0,
                }.get(cursor, cursor + 1)
            paths[0xA10 + mask * 16 + n - 136 - 0xF00] = tuple(route)
    return paths


SCENE_TOPICS = {n for route in sequences().values() for n in route}


def scene_owner():
    body = (
        sub("EDID", z("BS00Talk"))
        + sub("DNAM", st.pack("<HBBII", 0x8010, 65, 0, 0, 0))
        + sub("NEXT", b"")
        + sub("ANAM", p(2))
    )
    for slot, name, ref in [(0, "Ice", LOCAL + 0x898), (1, "Serana", 0x01002B74)]:
        # Allow disabled/reserved refs without reserving them from Dawnguard.
        body += (
            sub("ALST", p(slot))
            + sub("ALID", z(name))
            + sub("FNAM", p(0x280))
            + sub("ALFR", p(ref))
            + sub("VTCK", p(0))
            + sub("ALED", b"")
        )
    return body


def scene(start, route):
    body = sub("EDID", z(f"BS00Conversation{0xF00 + start:03X}")) + sub("FNAM", p(2))
    phase = (
        sub("HNAM", b"")
        + sub("NAM0", z(""))
        + sub("NEXT", b"") * 2
        + sub("WNAM", p(200))
        + sub("HNAM", b"")
    )
    body += phase * len(route)
    duo = (
        any(n in SERANA_TOPICS for n in route)
        or 130 <= route[0] <= 152
        or 200 <= route[0] <= 214
    )
    for actor in range(2 if duo else 1):
        # Prevent activation during the exchange. End on combat or death.
        body += (
            sub("ALID", p(actor))
            + sub("LNAM", p(1))
            + sub("DNAM", p(0x1A))
        )
    for pos, n in enumerate(route):
        actor = int(n in SERANA_TOPICS)
        target = 1 - actor if duo and n not in (152, 214) else 0xFFFFFFFF
        body += (
            sub("ANAM", b"\0\0")
            + sub("NAM0", z(""))
            + sub("ALID", p(actor))
            + sub("INAM", p(pos + 1))
            + sub("SNAM", p(pos))
            + sub("ENAM", p(pos))
            + sub("DATA", p(D + n))
            + sub("HTID", p(target))
            + sub("DMAX", st.pack("<f", 10))
            + sub("DMIN", st.pack("<f", 1))
            + sub("DEMO", p(0))
            + sub("DEVA", p(0))
            + sub("ANAM", b"")
        )
    return (
        body
        + sub("NEXT", b"")
        + sub("PNAM", p(Q + 4))
        + sub("INAM", p(len(route)))
        + sub("VNAM", p(3) * 4)
    )


def compile_esp(base, graph):
    groups = defaultdict(list)
    offset = 24 + u(base, 4)
    while offset < len(base):
        size = u(base, offset + 4)
        assert base[offset : offset + 4] == b"GRUP" and size >= 24
        k = base[offset + 8 : offset + 12].decode()
        content = base[offset + 24 : offset + size]
        groups[k].append(npc(content) if k == "NPC_" else content)
        offset += size

    def add(k, j, a):
        groups[k].append(record(k, j, 0, a))

    add("VTYP", VT, sub("EDID", z("BSIceVoice")) + sub("DNAM", b"\x02"))
    quest = (
        sub("EDID", z("BS00"))
        + sub("FULL", z("下山的人"))
        + sub("DNAM", st.pack("<HBBII", 0x8011, 60, 0, 0, 0))
        + sub("NEXT", b"")
    )
    for n, title in OBJECTIVES.items():
        quest += (
            sub("QOBJ", st.pack("<H", n)) + sub("FNAM", p(0)) + sub("NNAM", z(title))
        )
    add("QUST", Q, quest + sub("ANAM", p(0)))
    # A completed quest in an old save cannot display fresh objectives reliably.
    # Start this separate journal only for the affected save, without resetting BS00.
    repair = (
        sub("EDID", z("BS00Promise"))
        + sub("FULL", z("下山的人 · 未竟的约定"))
        + sub("DNAM", st.pack("<HBBII", 0x8010, 60, 0, 0, 0))
        + sub("NEXT", b"")
    )
    for n, title in OBJECTIVES.items():
        if n >= 65:
            repair += (
                sub("QOBJ", st.pack("<H", n))
                + sub("FNAM", p(0))
                + sub("NNAM", z(title))
            )
    add("QUST", Q + 2, repair + sub("ANAM", p(0)))
    add(
        "GLOB",
        Q + 3,
        sub("EDID", z("BS00PromiseState")) + sub("FNAM", b"f") + sub("FLTV", p(0)),
    )
    add("QUST", Q + 4, scene_owner())
    for start, route in sequences().items():
        assert all(graph[n][0] == "-" for n in route)
        add("SCEN", F + start, scene(start, route))
    groups["PACK"].append(follow())
    for n in [0, *graph]:
        add(
            "GLOB",
            G + n,
            sub("EDID", z(f"BS00Gate{n:03}")) + sub("FNAM", b"f") + sub("FLTV", p(0)),
        )
    for n, (title, ids) in graph.items():
        root = title != "-"
        greeting = 153 <= n <= 155
        goodbye = 167 <= n <= 169
        tag = f"BSN{n:03}"
        dial = b"" if n in SCENE_TOPICS else sub("EDID", z(tag))
        if root:
            add(
                "DLBR",
                B + n,
                sub("EDID", z("Branch" + tag))
                + sub("QNAM", p(Q))
                + sub("TNAM", p(0))
                + sub("DNAM", p(1))
                + sub("SNAM", p(D + n)),
            )
            dial += sub("FULL", z(title))
        dial += sub("PNAM", st.pack("<f", 35.0 if n in ADVANCE else 65.0))
        if root:
            dial += sub("BNAM", p(B + n))
        dial += (
            sub("QNAM", p(Q + 4 if n in SCENE_TOPICS else Q))
            + sub(
                "DATA",
                p(0)
                if root
                else bytes.fromhex(
                    "00074900" if greeting else "00074800" if goodbye else "00020e00"
                ),
            )
            + sub(
                "SNAM",
                b"CUST"
                if root
                else b"HELO"
                if greeting
                else b"GBYE"
                if goodbye
                else b"SCEN",
            )
            + sub("TIFC", p(1))
        )
        info = (
            sub(
                "ENAM",
                p(0x201 if n in (61, 123, 124, 217) or 156 <= n <= 161 else 0x200),
            )
            + sub("TPIC", p(D + n))
            + sub("PNAM", p(0))
            + sub("CNAM", b"\0")
        )
        for pos, key in enumerate(ids, 1):
            info += (
                sub("TRDT", st.pack("<IIIB3xIB3x", 0, 0, 0, pos, 0, 0))
                + sub("NAM1", z(LINES[key][0]))
                + sub("NAM2", b"\0")
                + sub("NAM3", b"\0")
            )
        info += cond(72, 0x01002B6C if n in SERANA_TOPICS else LOCAL + 0x805)
        if root or greeting or goodbye:
            info += cond(74, G + n)
        groups["DIAL"].append(
            record("DIAL", D + n, 0, dial)
            + group(p(D + n), 7, record("INFO", I + n, 0, info))
        )
    order = "GLOB TXST HDPT RACE MGEF SPEL ARMO NPC_ CELL DIAL QUST PACK FLST ARMA VTYP SHOU DLBR RELA SCEN OTFT CLFM".split()
    assert set(order) == set(groups)
    body = b"".join(group(k.encode(), 0, b"".join(groups[k])) for k in order)
    count = len(list(records(body))) + len(groups) + 4 + len(graph)
    head = bytearray(base[: 24 + u(base, 4)])
    st.pack_into("<II", head, 34, count, 0xF01 + max(sequences()))
    return bytes(head) + body


def stem(n, pos):
    voice = (
        "Sound/Voice/BingShuang.esp/DLC1SeranaVoice" if n in SERANA_TOPICS else VOICE
    )
    if n in SCENE_TOPICS:
        return f"{voice}/bs00talk__{0xC00 + n:08x}_{pos}"
    return f"{voice}/bs00_bsn{n:03}_{0xC00 + n:08x}_{pos}"


def verify_audio(bundle):
    from bs_scene_audio import check_scene_audio

    check_scene_audio(
        bundle,
        PLUGIN,
        {
            D + n: "DLC1SeranaVoice" if n in SERANA_TOPICS else "BSIceVoice"
            for n in SCENE_TOPICS
        },
    )


def verify(esp, graph):
    rows = list(records(esp))
    byid = {j: (t, list(fields(a))) for t, j, _, a in rows}
    assert len(byid) == len(rows)
    assert dict(byid[LOCAL + 0x805][1])["VTCK"] == p(VT)
    assert byid[VT] == ("VTYP", [("EDID", z("BSIceVoice")), ("DNAM", b"\x02")])
    assert max(j for _, j, _, _ in rows) == F + max(sequences())
    for start, route in sequences().items():
        kind, parts = byid[F + start]
        assert kind == "SCEN" and dict(parts)["PNAM"] == p(Q + 4)
        assert [u(v) - D for k, v in parts if k == "DATA"] == list(route)
        assert [u(v) for k, v in parts if k == "SNAM"] == list(range(len(route)))
        assert [u(v) for k, v in parts if k == "ALID"][-len(route) :] == [
            int(n in SERANA_TOPICS) for n in route
        ]
    assert dict(byid[LOCAL + 0x898][1])["NAME"] == p(LOCAL + 0x805)
    assert [u(v) for k, v in byid[LOCAL + 0x805][1] if k == "PKID"] == [F, 0x2AC7B]
    assert [u(v) - LOCAL for k, v in byid[LOCAL + 0x805][1] if k == "SPLO"] == [
        0x950,
        0x951,
        0x952,
        0x960,
        0x961,
        0x962,
    ]
    for n, (title, ids) in graph.items():
        assert byid[D + n][0] == "DIAL" and byid[I + n][0] == "INFO"
        assert [v for k, v in byid[I + n][1] if k == "NAM1"] == [
            z(LINES[i][0]) for i in ids
        ]
        assert (B + n in byid) == (title != "-")
        if title != "-":
            dial = dict(byid[D + n][1])
            assert dial["FULL"] == z(title)
            assert st.unpack("<f", dial["PNAM"])[0] == (35.0 if n in ADVANCE else 65.0)
    print(len(graph), "topics;", len(LINES), "takes;", len(rows), "records")


def build():
    ck = GAME / "TOOLS/+creation kit"
    inc = ";".join(
        map(str, [SOURCE, GAME / "SkyrimSE/Data/Scripts", ck / "Data/Source/Scripts"])
    )
    WORK.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        [
            str(ck / "Papyrus Compiler/PapyrusCompiler.exe"),
            "IceBridge",
            "-i=" + inc,
            "-o=" + str(WORK),
            "-f=" + str(ck / "Data/Source/Scripts/TESV_Papyrus_Flags.flg"),
        ],
        check=True,
    )
    graph = routes()
    with (
        zipfile.ZipFile(BASE) as base,
        zipfile.ZipFile(OUTPUT, "w", zipfile.ZIP_DEFLATED, compresslevel=1) as dest,
    ):
        esp = compile_esp(base.read(PLUGIN), graph)
        verify(esp, graph)
        for name in base.namelist():
            if name not in [PLUGIN, DLL.as_posix()] and not name.endswith("/"):
                data = (ROOT / "appearance/iris.dds").read_bytes() if name.lower().endswith(
                    "/eyes15.dds") else base.read(name)
                dest.writestr(name, data)
        dest.writestr(PLUGIN, esp)
        dest.write(ROOT / "native/build/windows/x64/release/BS00Native.dll", DLL)
        dest.write(WORK / "IceBridge.pex", "Scripts/IceBridge.pex")
        dest.writestr("SEQ/BingShuang.seq", p(Q))
        from probe_mesh import assets
        for path, data in assets():
            dest.writestr(path, data)
        files = {i: pair(i) for i in LINES}
        for n, (_, ids) in graph.items():
            for pos, key in enumerate(ids, 1):
                for file in files[key]:
                    dest.write(file, stem(n, pos) + file.suffix)
    with zipfile.ZipFile(OUTPUT) as check:
        assert check.testzip() is None
        assert len(check.namelist()) == len(set(check.namelist()))
        verify_audio(check)
        print(OUTPUT, len(check.namelist()))


if __name__ == "__main__":
    build()
