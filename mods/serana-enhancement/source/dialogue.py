"""Compile the approved chapter graph. Slots are persistent IDs, never renumber."""

import os
import hashlib
import re
import struct as st
import subprocess
import wave
from pathlib import Path
from voice_chapter1 import script, STORY

SOURCE = Path(__file__).parent
GAME = Path(os.getenv("SN_GAME", "C:/Users/linos/Desktop/games/+skyrim"))
TAKES = Path(
    os.getenv(
        "SN_TAKES", "D:/-dev-/VoiceStudio/output/local/SeranaNocturne/SN01-R3-v4/takes"
    )
)
QUEST = 0x03000800
TOPIC, INFO, GATE, BRANCH = (0x03000000 + i for i in (0xA00, 0xB80, 0xD00, 0xE80))
# Only extend choices. Original responses, scripts, identity checks and links survive.
EXTRA = {
    0xB668: [1, 6],
    0x11965: [12],
    0x11972: [12],
    0x1197C: [12],
    0x11977: [7, 11, 14, 15, 19, 26, 30],
    0x1196F: [7, 11, 14, 15, 19, 26, 30],
    0x11962: [13, 15, 19, 26, 30],
    0x11963: [13, 15, 19, 26, 30],
    0x1197E: [34, 35, 36],
    0x1197F: [24, 25, 33, 43, 46, 49],
    0x1197A: [37, 40, 52, 43, 46, 49],
}
SPECIAL = {4, 11, 23, 26, 52, 96, 97, 109, 110, 148, 155}


def graph():
    voices = script()
    players = {}
    for path in STORY.glob("01?-*.md"):
        for key, line in re.findall(
            r"^\| ([A-M]\d\d) \| 玩 \| (.*?) \|", path.read_text("utf-8-sig"), re.M
        ):
            players[key] = line
    routes = {}
    for line in (SOURCE / "chapter1.txt").read_text("utf8").splitlines():
        if not line or line.startswith("#"):
            continue
        slot, key, answers, *links = line.split()
        i = int(slot)
        assert 0 < i < 384 and i not in routes
        title = None if key == "-" else players[key.lstrip("*")]
        replies = answers.split(",")
        assert all(a in voices for a in replies), line
        routes[i] = (key, title, replies, links)
    reachable = set(sum(EXTRA.values(), [])) | {
        i for i, (k, *_) in routes.items() if k.startswith(("*", "-"))
    }

    def visit(i, path):
        assert i not in path, path
        reachable.add(i)
        for link in routes[i][3]:
            if link.startswith("@"):
                continue
            target = int(link)
            # Both questions remove themselves when answered.
            if target in (96, 97) and target in path:
                continue
            visit(target, path + [i])

    for i in list(reachable):
        visit(i, [])
    assert reachable == routes.keys(), routes.keys() - reachable
    return routes, voices


def stock(groups):
    from build import records, fields, sub, z, u, record, group, p

    data = GAME / "SkyrimSE/Data"

    def table(ext):
        buf = (data / "strings" / ("Dawnguard_chinese." + ext)).read_bytes()

        def lookup(idx):
            for j in range(8, 8 + 8 * u(buf), 8):
                if u(buf, j) == idx:
                    off = (
                        8
                        + 8 * u(buf)
                        + u(buf, j + 4)
                        + (4 if ext == "ILSTRINGS" else 0)
                    )
                    return buf[off : buf.index(b"\0", off) + 1]
            raise KeyError(idx)

        return lookup

    local = {"NAM1": table("ILSTRINGS"), "FULL": table("STRINGS")}
    master = (data / "Dawnguard.esm").read_bytes()
    start = 24 + u(master, 4)
    while master[start + 8 : start + 12] != b"DIAL":
        assert master[start : start + 4] == b"GRUP" and u(master, start + 4) >= 24
        start += u(master, start + 4)
    ids = set()
    children = {}
    for t, j, f, body in records(master, start + 24, start + u(master, start + 4)):
        if t == "DIAL":
            parent = j
            ids.add(j)
            original = (f, body)
        elif t == "INFO" and j - 0x02000000 in EXTRA:
            children.setdefault(parent, [original, []])[1].append((j, f, body))
    assert sum(len(c) for _, c in children.values()) == len(EXTRA)
    for j, ((flags, body), children) in children.items():

        def encode(blob, more=()):
            out = b""
            for k, v in fields(blob):
                if k == "TRDT" and more:
                    out += b"".join(sub("TCLT", p(TOPIC + i)) for i in more)
                    more = ()
                out += sub(k, local[k](u(v)) if k in local else v)
            assert not more
            return out

        blob = b"".join(
            record("INFO", i, f, encode(b, EXTRA[i & 0xFFFFFF])) for i, f, b in children
        )
        groups["DIAL"].append(
            record("DIAL", j, flags, encode(body)) + group(p(j), 7, blob)
        )
    return ids


def add(groups):
    from build import record, sub, p, z, group

    routes, voices = graph()
    ids = stock(groups)

    def put(t, j, b):
        groups[t].append(record(t, j, 0, b))

    put(
        "QUST",
        QUEST,
        sub("EDID", z("SN01"))
        + sub("DNAM", st.pack("<HBBII", 0x8011, 45, 0, 0, 0))
        + sub("NEXT", b"")
        + sub("ANAM", p(0)),
    )

    def cond(fn, arg, val=1, op=0, second=0, player=False):
        return sub(
            "CTDA",
            st.pack(
                "<IfIIIIII",
                op,
                val,
                fn,
                arg,
                second,
                2 if player else 0,
                20 if player else 0,
                0xFFFFFFFF,
            ),
        )

    owners = {}

    def assign(i, owner):
        if i in owners:
            return
        owners[i] = owner
        for target in routes[i][3]:
            if not target.startswith("@") and not routes[int(target)][0].startswith(
                "*"
            ):
                assign(int(target), owner)

    for slot, (choice, *_) in routes.items():
        if choice.startswith("*"):
            assign(slot, BRANCH + slot)
    for i, (key, title, replies, links) in routes.items():
        root = key.startswith("*")
        tag = f"SN1N{i:03}"
        if root or i in SPECIAL:
            put(
                "GLOB",
                GATE + i,
                sub("EDID", z("SN01Gate" + tag))
                + sub("FNAM", b"f")
                + sub("FLTV", p(0)),
            )
        if root:
            put(
                "DLBR",
                BRANCH + i,
                sub("EDID", z("SN01Branch" + tag))
                + sub("QNAM", p(QUEST))
                + sub("TNAM", p(0))
                + sub("DNAM", p(1))
                + sub("SNAM", p(TOPIC + i)),
            )
        dial = sub("EDID", z(tag))
        if title:
            dial += sub("FULL", z(title))
        dial += sub("PNAM", st.pack("<f", 45))
        if root:
            dial += sub("BNAM", p(BRANCH + i))
        elif title:
            dial += sub("BNAM", p(0x020038FB if i <= 54 else owners[i]))
        dial += sub("QNAM", p(QUEST))
        dial += (
            sub("DATA", p(0) if title else bytes.fromhex("00020e00"))
            + sub("SNAM", b"CUST" if title else b"SCEN")
            + sub("TIFC", p(1))
        )
        info = (
            sub("ENAM", p(0xA40 if links == ["@1194B"] else 0xA00))
            + sub("TPIC", p(TOPIC + i))
            + sub("PNAM", p(0))
            + sub("CNAM", b"\0")
        )
        for link in links:
            target = (
                0x02000000 + int(link[1:], 16)
                if link.startswith("@")
                else TOPIC + int(link)
            )
            assert target in ids or target - TOPIC in routes
            info += sub("TCLT", p(target))
        for n, a in enumerate(replies, 1):
            info += (
                sub("TRDT", st.pack("<IIIB3xIB3x", 0, 0, 0, n, 0, 0))
                + sub("NAM1", z(voices[a][0]))
                + sub("NAM2", b"\0")
                + sub("NAM3", b"\0")
            )
        info += cond(72, 0x02002B6C)
        if i > 54:
            info += cond(58, 0x02002F65, 5, 0x60) + cond(58, 0x02002F65, 20, 0x80)
        if root or i in SPECIAL:
            info += cond(74, GATE + i)
        if i in (109, 110, 380):
            info += cond(47, 0x02018EF3, 1, 0x60, player=True)
        if (
            79 <= i <= 112
            or 372 <= i <= 374
            or 377 <= i <= 380
            or i in (125, 337, 338, 339, 340, 341, 342, 348)
        ):
            info += cond(560, 0xA82BB, 0, player=True)
        groups["DIAL"].append(
            record("DIAL", TOPIC + i, 0, dial)
            + group(p(TOPIC + i), 7, record("INFO", INFO + i, 0, info))
        )
    print(
        len(routes),
        "topics,",
        len({a for _, _, r, _ in routes.values() for a in r}),
        "unique spoken lines",
    )


def assets(out, dest):
    ck = GAME / "TOOLS/+creation kit"
    inc = ";".join(
        map(
            str,
            [SOURCE, GAME / "SkyrimSE/Data/Scripts/Source", ck / "Data/Source/Scripts"],
        )
    )
    subprocess.run(
        [
            str(ck / "Papyrus Compiler/PapyrusCompiler.exe"),
            "SN01Voice",
            "-i=" + inc,
            "-o=" + str(dest),
            "-f=" + str(ck / "Data/Source/Scripts/TESV_Papyrus_Flags.flg"),
        ],
        check=True,
    )
    out.write(dest / "SN01Voice.pex", "Scripts/SN01Voice.pex")
    out.writestr("SEQ/SeranaNocturne.seq", st.pack("<I", QUEST))
    routes, _ = graph()
    cache = dest / "voice44100"
    cache.mkdir(exist_ok=True)
    sox = Path(
        os.getenv("SN_SOX", "D:/-dev-/VoiceStudio/environment/sox/sox-14.4.2/sox.exe")
    )
    for i, (_, _, replies, _) in routes.items():
        for n, key in enumerate(replies, 1):
            name = f"sn01_sn1n{i:03}_{(INFO+i)&0xffffff:08x}_{n}.wav"
            path = TAKES / f"SN01-{key}.wav"
            with wave.open(str(path)) as f:
                assert (f.getnchannels(), f.getsampwidth(), f.getframerate()) == (
                    1,
                    2,
                    24000,
                ) and f.getnframes() > 0
            converted = cache / (hashlib.sha256(path.read_bytes()).hexdigest() + ".wav")
            if not converted.exists():
                subprocess.run(
                    [
                        str(sox),
                        "-R",
                        str(path),
                        "-b",
                        "16",
                        str(converted),
                        "rate",
                        "-v",
                        "44100",
                    ],
                    check=True,
                )
            with wave.open(str(converted)) as w:
                assert (
                    w.getframerate() == 44100
                    and w.getnframes() > 0
                    and w.getnchannels() == 1
                )
            out.write(
                converted, "Sound/Voice/SeranaNocturne.esp/DLC1SeranaVoice/" + name
            )
