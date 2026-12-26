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
VERSION = "2.4.2"
BASE = ROOT / "build/BingShuang-2.0.3.zip"
OUTPUT = ROOT / f"build/BingShuang-{VERSION}.zip"
VT = LOCAL + 0xA01
Q = LOCAL + 0xA00
D, I, G, B = [LOCAL + x for x in (0xB00, 0xC00, 0xD00, 0xE00)]
F = LOCAL + 0xF00
VOICE = "Sound/Voice/BingShuang.esp/BSIceVoice"
SERANA_TOPICS = {key + 17 if key <= 135 else key - 9 for key in SERANA}
OBJECTIVES = {
    10: "在黎明守卫堡垒下方的空地与冰霜交谈",
    20: "接下调查幽窟地穴的任务，回堡垒下方的空地找冰霜",
    30: "与冰霜离开黎明峡谷，听听她的请求",
    40: "和冰霜商量如何处置吸血鬼",
    50: "与冰霜探索幽窟地穴，留意她的发现",
    51: "和冰霜谈谈她的母亲",
    52: "与冰霜探索幽窟地穴，留意冰晶上的纹路",
    60: "与冰霜谈谈石棺里的发现",
    65: "结束对话，带冰霜走近瑟拉娜，听她请求血样",
    66: "瑟拉娜提出交易。与冰霜确认一同护送她回家",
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
            sub(k, z("BS00Follow") if k == "EDID" else v)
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
        dial = sub("EDID", z(tag))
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
            sub("QNAM", p(Q))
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
            sub("ENAM", p(0x201 if n in (61, 123, 124) or 156 <= n <= 161 else 0x200))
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
    order = "GLOB TXST HDPT RACE MGEF SPEL ARMO NPC_ CELL DIAL QUST PACK FLST ARMA VTYP SHOU DLBR RELA OTFT CLFM".split()
    assert set(order) == set(groups)
    body = b"".join(group(k.encode(), 0, b"".join(groups[k])) for k in order)
    count = len(list(records(body))) + len(groups) + 4 + len(graph)
    head = bytearray(base[: 24 + u(base, 4)])
    st.pack_into("<II", head, 34, count, 0xF01)
    return bytes(head) + body


def stem(n, pos):
    voice = (
        "Sound/Voice/BingShuang.esp/DLC1SeranaVoice" if n in SERANA_TOPICS else VOICE
    )
    return f"{voice}/bs00_bsn{n:03}_{0xC00 + n:08x}_{pos}"


def verify(esp, graph):
    rows = list(records(esp))
    byid = {j: (t, list(fields(a))) for t, j, _, a in rows}
    assert len(byid) == len(rows)
    assert dict(byid[LOCAL + 0x805][1])["VTCK"] == p(VT)
    assert byid[VT] == ("VTYP", [("EDID", z("BSIceVoice")), ("DNAM", b"\x02")])
    assert max(j for _, j, _, _ in rows) == F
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
            "BS00Bridge",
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
                dest.writestr(name, base.read(name))
        dest.writestr(PLUGIN, esp)
        dest.write(ROOT / "native/build/windows/x64/release/BS00Native.dll", DLL)
        dest.write(WORK / "BS00Bridge.pex", "Scripts/BS00Bridge.pex")
        dest.writestr("SEQ/BingShuang.seq", p(Q))
        files = {i: pair(i) for i in LINES}
        for n, (_, ids) in graph.items():
            for pos, key in enumerate(ids, 1):
                for file in files[key]:
                    dest.write(file, stem(n, pos) + file.suffix)
    with zipfile.ZipFile(OUTPUT) as check:
        assert check.testzip() is None
        assert len(check.namelist()) == len(set(check.namelist()))
        print(OUTPUT, len(check.namelist()))


if __name__ == "__main__":
    build()
