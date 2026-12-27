"""Compile the approved chapter graph. Slots are persistent IDs, never renumber."""

import os
import lips
import re
import struct as st
import subprocess
from pathlib import Path
from voice_chapter1 import script, STORY, later

SOURCE = Path(__file__).parent
GAME = Path(os.getenv("SN_GAME", "C:/Users/linos/Desktop/games/+skyrim"))
QUEST = 0x03000800
TOPIC, INFO, GATE, BRANCH = (0x03000000 + i for i in (0xA00, 0xB80, 0xD00, 0xE80))


# One allocation table for both the creation pipeline and SKSE event decoding.
ROAD = {}
for line in (SOURCE.parent / "native/src/roads.def").read_text("ascii").splitlines():
    if line.startswith("ROAD("):
        slot, *ids = map(lambda v: int(v, 0), line[5:-1].split(", "))
        ROAD[slot] = dict(zip((TOPIC, INFO, GATE, BRANCH), ids, strict=True))


# Keep every 0.3.x ID stable. The second bank uses unused ranges below 0xA00.
def fid(base, slot):
    if slot in ROAD:
        assert ROAD[slot][base]
        return 0x03000000 + ROAD[slot][base]
    if 0 < slot < 384:
        return base + slot
    if 504 <= slot < 512:
        return (
            0x03000000
            + {TOPIC: 0x948, INFO: 0x852, GATE: 0x8F0, BRANCH: 0x8F8}[base]
            + slot
            - 504
        )
    if 480 <= slot < 504:
        assert base != BRANCH or slot < 496
        return (
            0x03000000
            + {TOPIC: 0x917, INFO: 0x92F, GATE: 0x8E0, BRANCH: 0x9F0}[base]
            + slot
            - 480
        )
    assert 416 <= slot < 480
    return (
        0x03000000
        + {TOPIC: 0x860, INFO: 0x8A0, GATE: 0x970, BRANCH: 0x9B0}[base]
        + slot
        - 416
    )


ROAD_MOODS = {
    key: (emotion, strength)
    for emotion, strength, keys in [
        (5, 18, "A21 A22 B32 B82 C04 D40 D43 D46 F04 H16 H23 I39 I44 J67 K14 K23 K39 K47 K51"),
        (4, 20, "C14 D55 E25 H18 H21 J30 J32 K45"),
        (7, 16, "A27 B39 C02 E14 H14 J33 J61 K35 K49"),
        (6, 17, "F12 J65 K21"),
    ]
    for key in keys.split()
}

WAKE = 416
WAKE_OPTIONS = (417, 418, 419, 420)
WAKE_STEM = "dlc1vq01rn_dlc1vq01seranao_000008a0_1"


def opening(slot):
    return slot <= 54 or slot in (381, 382, 383) or 416 <= slot <= 422 or 516 <= slot <= 520


EXTRA = {
    0xB668: [1, 6, 383, 516],
    0x1195E: [421],
    0x11965: [12, 517, 518],
    0x11972: [12, 517, 518],
    0x1197C: [12, 517, 518],
    0x11977: [7, 11, 14, 15, 19, 26, 30, 422, 381, 382],
    0x1196F: [7, 11, 14, 15, 19, 26, 30, 422, 381, 382],
    0x11962: [13, 15, 19, 26, 30, 422, 381, 382],
    0x11963: [13, 15, 19, 26, 30, 422, 381, 382],
    0x1197E: [34, 35, 36, 519, 520],
    0x1197F: [24, 25, 33, 43, 46, 49, 519, 520],
    0x1197A: [37, 40, 52, 43, 46, 49, 381, 382],
}
SPECIAL = {
    516, 517, 518, 519, 520, 523,
    381,
    382,
    383,
    4,
    11,
    23,
    26,
    30,
    52,
    72,
    96,
    97,
    105,
    109,
    110,
    142,
    148,
    155,
    185,
    365,
    371,
    422,
    448,
    453,
}


def graph():
    voices = script()
    players = {"N01": "我找到一张手令。我想知道那些吸血鬼为什么要找你。"}
    for path in STORY.glob("01?-*.md"):
        for key, line in re.findall(
            r"^\| ([A-M]\d\d) \| 玩 \| (.*?) \|", path.read_text("utf-8-sig"), re.M
        ):
            players[key] = line
    for item in (SOURCE / "road-prompts.txt").read_text("utf-8-sig").splitlines():
        key, title = item.split(" ", 1)
        assert key not in players
        players[key] = title
    routes = {}
    for line in (SOURCE / "chapter1.txt").read_text("utf8").splitlines():
        if not line or line.startswith("#"):
            continue
        slot, key, answers, *links = line.split()
        i = int(slot)
        assert (0 < i < 384 or 416 < i < 480 or i in ROAD) and i not in routes
        title = None if key in ("-", "!") else players[key.lstrip("*")]
        replies = answers.split(",")
        assert all(a in voices for a in replies), line
        routes[i] = (key, title, replies, links)
    for i, title, _, links in later():
        assert 480 <= i < 512 and i not in routes
        key = f"R{i}"
        routes[i] = (
            ("*" if i < 496 or 504 <= i < 510 else "") + key,
            title,
            [key],
            links,
        )
    reachable = (
        set(WAKE_OPTIONS)
        | set(sum(EXTRA.values(), []))
        | {i for i, (k, *_) in routes.items() if k.startswith(("*", "-"))}
    )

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
        visit(i, [97] if i in (467, 468) else [96] if i == 466 else [])
    assert reachable == routes.keys(), routes.keys() - reachable
    used = {"E01"} | {a for route in routes.values() for a in route[2]}
    assert used == voices.keys(), voices.keys() - used
    assert ROAD.keys() == {i for i in routes if i >= 516}
    for slot, ids in ROAD.items():
        root = routes[slot][0].startswith("*")
        assert bool(ids[BRANCH]) == root and bool(ids[GATE]) == (root or slot in SPECIAL)
    return routes, voices


def stock(groups, voices):
    from build import records, fields, sub, z, u, record, group, p

    data = GAME / "SkyrimSE/Data"

    def table(ext):
        buf = (data / "strings" / ("Dawnguard_chinese." + ext)).read_bytes()

        def lookup(idx):
            for j in range(8, 8 + 8 * u(buf), 8):
                if u(buf, j) == idx:
                    off = (
                        8 + 8 * u(buf) + u(buf, j + 4) + (4 if ext != "STRINGS" else 0)
                    )
                    return buf[off : buf.index(b"\0", off) + 1]
            raise KeyError(idx)

        return lookup

    local = {"NAM1": table("ILSTRINGS"), "FULL": table("STRINGS")}
    master = (data / "Dawnguard.esm").read_bytes()
    import journal

    local["CNAM"] = table("DLSTRINGS")
    journal.add(groups, master, local)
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

        def encode(blob, more=(), ident=0):
            out = b""
            for k, v in fields(blob):
                if ident == 0x1195E and k == "TCLT":
                    assert u(v) == 0x0201194B
                    continue
                if ident == 0xB668 and k == "PNAM":
                    v = p(fid(INFO, WAKE))
                if j == 0x0200B665 and k == "TIFC":
                    v = p(3)
                if k == "TRDT" and more:
                    out += b"".join(sub("TCLT", p(fid(TOPIC, i))) for i in more)
                    more = ()
                out += sub(k, local[k](u(v)) if k in ("NAM1", "FULL") else v)
            assert not more
            return out

        blob = b"".join(
            record("INFO", i, f, encode(b, EXTRA[i & 0xFFFFFF], i & 0xFFFFFF))
            for i, f, b in children
        )
        if j == 0x0200B665:
            # Keep the vanilla force-greet fragment (unblocks activation) and quest checks.
            # Only offer the new opener once, and never when SDA owns that script.
            wake = b""
            for k, v in fields(next(b for i, _, b in children if i == 0x0200B668)):
                if k == "TCLT":
                    continue
                if k == "TRDT":
                    wake += b"".join(
                        sub("TCLT", p(fid(TOPIC, x))) for x in WAKE_OPTIONS
                    )
                if k == "ENAM":
                    v = p(u(v) | 0x204)
                if k == "NAM1":
                    v = z(voices["E01"][0])
                wake += sub(k, v)
            wake += sub(
                "CTDA",
                st.pack("<IfIIIIII", 0, 1, 74, fid(GATE, WAKE), 0, 0, 0, 0xFFFFFFFF),
            )
            blob = record("INFO", fid(INFO, WAKE), 0, wake) + blob
        groups["DIAL"].append(
            record("DIAL", j, flags, encode(body)) + group(p(j), 7, blob)
        )
    return ids


def add(groups):
    from build import record, sub, p, z, group

    routes, voices = graph()
    ids = stock(groups, voices)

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

    put(
        "GLOB",
        fid(GATE, WAKE),
        sub("EDID", z("SN01Wake")) + sub("FNAM", b"f") + sub("FLTV", p(0)),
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
            assign(slot, fid(BRANCH, slot))
    for i, (key, title, replies, links) in routes.items():
        root = key.startswith("*")
        tag = f"SN1N{i:03}"
        if root or i in SPECIAL:
            put(
                "GLOB",
                fid(GATE, i),
                sub("EDID", z("SN01Gate" + tag))
                + sub("FNAM", b"f")
                + sub("FLTV", p(0)),
            )
        if root:
            put(
                "DLBR",
                fid(BRANCH, i),
                sub("EDID", z("SN01Branch" + tag))
                + sub("QNAM", p(QUEST))
                + sub("TNAM", p(0))
                + sub("DNAM", p(1))
                + sub("SNAM", p(fid(TOPIC, i))),
            )
        dial = sub("EDID", z(tag))
        if title:
            dial += sub("FULL", z(title))
        dial += sub("PNAM", st.pack("<f", 45))
        if root:
            dial += sub("BNAM", p(fid(BRANCH, i)))
        elif title or key == "!":
            dial += sub("BNAM", p(0x020038FB if opening(i) else owners[i]))
        dial += sub("QNAM", p(QUEST))
        dial += (
            sub("DATA", p(0) if title or key == "!" else bytes.fromhex("00020e00"))
            + sub("SNAM", b"CUST" if title or key == "!" else b"SCEN")
            + sub("TIFC", p(1))
        )
        info = (
            sub("ENAM", p(0x240 if links == ["@1194B"] else 0x200))
            + sub("TPIC", p(fid(TOPIC, i)))
            + sub("PNAM", p(0))
            + sub("CNAM", b"\0")
        )
        for link in links:
            target = (
                0x02000000 + int(link[1:], 16)
                if link.startswith("@")
                else fid(TOPIC, int(link))
            )
            assert target in ids if link.startswith("@") else int(link) in routes
            info += sub("TCLT", p(target))
        for n, a in enumerate(replies, 1):
            emotion, strength = ROAD_MOODS.get(a, (0, 0))
            info += (
                sub("TRDT", st.pack("<IIIB3xIB3x", emotion, strength, 0, n, 0, int(bool(emotion))))
                + sub("NAM1", z(voices[a][0]))
                + sub("NAM2", b"\0")
                + sub("NAM3", b"\0")
            )
        info += cond(72, 0x02002B6C)
        if 484 <= i < 496 or 504 <= i < 510:
            info += cond(58, 0x020098CB, 20, 0x60) + cond(58, 0x020098CB, 200, 0x80)
        elif (i < 480 or i in ROAD) and not opening(i):
            info += cond(58, 0x02002F65, 5, 0x60) + cond(58, 0x02002F65, 20, 0x80)
        if root or i in SPECIAL:
            info += cond(74, fid(GATE, i))
        if i in (109, 110, 380, 478):
            info += cond(47, 0x02018EF3, 1, 0x60, player=True)
        if (
            79 <= i <= 112
            or i in (521, 522, 523, 539, 540)
            or 372 <= i <= 374
            or 377 <= i <= 380
            or i
            in (
                443,
                444,
                445,
                446,
                447,
                448,
                449,
                450,
                466,
                467,
                468,
                469,
                470,
                475,
                476,
                477,
                478,
                479,
            )
            or i in (125, 337, 338, 339, 340, 341, 342, 348)
        ):
            info += cond(560, 0xA82BB, 0, player=True)
        groups["DIAL"].append(
            record("DIAL", fid(TOPIC, i), 0, dial)
            + group(p(fid(TOPIC, i)), 7, record("INFO", fid(INFO, i), 0, info))
        )
    print(
        len(routes),
        "topics,",
        len({a for _, _, r, _ in routes.values() for a in r}) + 1,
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
    import reunion

    temp = dest / "reunion"
    temp.mkdir(exist_ok=True)
    reunion.sources(GAME, temp)
    for name in ("SN03Journal", *reunion.SCRIPTS):
        subprocess.run(
            [
                str(ck / "Papyrus Compiler/PapyrusCompiler.exe"),
                str((SOURCE if name == "SN03Journal" else temp) / (name + ".psc")),
                "-i=" + str(temp) + ";" + inc,
                "-o=" + str(temp),
                "-f=" + str(ck / "Data/Source/Scripts/TESV_Papyrus_Flags.flg"),
            ],
            check=True,
        )
        out.write(temp / (name + ".pex"), "Scripts/" + name + ".pex")
    out.writestr("SEQ/SeranaNocturne.seq", st.pack("<I", QUEST))
    routes, voices = graph()
    wake_wav, wake_lip, *_ = lips.generate("E01", voices["E01"][1])
    for path in (wake_wav, wake_lip):
        out.write(
            path,
            "Sound/Voice/SeranaNocturne.esp/DLC1SeranaVoice/" + WAKE_STEM + path.suffix,
        )
    files = {}
    for i, (_, _, replies, _) in routes.items():
        for n, key in enumerate(replies, 1):
            if key not in files:
                files[key] = lips.generate(key, voices[key][1])[:2]
            wav, lip = files[key]
            stem = f"Sound/Voice/SeranaNocturne.esp/DLC1SeranaVoice/sn01_sn1n{i:03}_{(fid(INFO,i))&0xffffff:08x}_{n}"
            out.write(wav, stem + ".wav")
            out.write(lip, stem + ".lip")
