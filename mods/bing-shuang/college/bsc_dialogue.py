"""Winterhold scene and menu records. Dialogue and SCEN share a single owning quest."""

import shutil

from cabin import H, ed
from forms import group, p, record, st, sub, z
from speech import pair

from performance import AWAY, SPEAKING

OWNER = H + 0x1502


def scene(index, ids, rows):
    body = ed(f"BSCScene{index}") + sub("FNAM", p(2))
    phase = (
        sub("HNAM", b"")
        + sub("NAM0", z(""))
        + sub("NEXT", b"") * 2
        + sub("WNAM", p(200))
        + sub("HNAM", b"")
    )
    body += phase * len(ids)
    roles = ["ISU".index(rows[str(n)][0]) for n in ids]
    for slot in sorted(set(roles)):
        body += sub("ALID", p(slot)) + sub("LNAM", p(1)) + sub("DNAM", p(0x1A))
    for i, n in enumerate(ids):
        who = roles[i]
        others = roles[i + 1 :] + roles[:i][::-1]
        target = next((v for v in others if v != who), 0xFFFFFFFF)
        if n in AWAY:
            target = 0xFFFFFFFF
        emotion, strength = SPEAKING.get(n, (0, 0))
        body += (
            sub("ANAM", bytes(2))
            + sub("NAM0", z(""))
            + sub("ALID", p(who))
            + sub("INAM", p(i + 1))
            + sub("SNAM", p(i))
            + sub("ENAM", p(i))
            + sub("DATA", p(H + 0x1000 + n))
            + sub("HTID", p(target))
            + sub("DMAX", st.pack("<f", 10))
            + sub("DMIN", st.pack("<f", 1))
            + sub("DEMO", p(emotion))
            + sub("DEVA", p(strength))
            + sub("ANAM", b"")
        )
    body += sub("NEXT", b"")
    return (
        body + sub("PNAM", p(OWNER)) + sub("INAM", p(len(ids))) + sub("VNAM", p(3) * 4)
    )


def cond(fn, arg, value=1):
    return sub("CTDA", st.pack("<IfIIIIII", 0, value, fn, arg, 0, 0, 0, 0xFFFFFFFF))


def add_dialogue(groups, rows, lines, picks):
    def add(k, n, data):
        groups[k].append(record(k, H + n, 0, data))

    owner = (
        ed("BSCTalk")
        + sub("DNAM", st.pack("<HBBII", 0x8010, 85, 0, 0, 0))
        + sub("NEXT", b"")
        + sub("ANAM", p(3))
    )
    for i, name in enumerate(["Ice", "Serana", "Urag"]):
        owner += (
            sub("ALST", p(i))
            + sub("ALID", z(name))
            + sub("FNAM", p(0x282))
            + sub("VTCK", p(0))
            + sub("ALED", b"")
        )
    add("QUST", 0x1502, owner)
    for n in [0x1500, 0x1501, 0x1503, 0x1504, *(0x1600 + int(k) for k in rows)]:
        add("GLOB", n, ed(f"BSCState{n}") + sub("FNAM", b"f") + sub("FLTV", p(0)))
    index = 0
    for ids in lines():
        for pos in range(len(ids)):
            add("SCEN", 0x2000 + index, scene(index, ids[pos:], rows))
            index += 1
    assert index < 0x1000
    for q, i, title, slot in picks():
        offset = q * 8 + i
        b = H + 0x3400 + offset
        d = H + 0x3800 + offset
        tag = f"BSCPick{offset}"
        add(
            "DLBR",
            b - H,
            ed(tag + "Branch")
            + sub("QNAM", p(OWNER))
            + sub("TNAM", p(0))
            + sub("DNAM", p(1))
            + sub("SNAM", p(d)),
        )
        dial = (
            ed(tag)
            + sub("FULL", z(title))
            + sub("PNAM", st.pack("<f", 96 - i))
            + sub("BNAM", p(b))
            + sub("QNAM", p(OWNER))
            + sub("DATA", p(0))
            + sub("SNAM", b"CUST")
            + sub("TIFC", p(1))
        )
        # Only the choice is silent. Its actual response runs in the next scene.
        info = (
            sub("ENAM", p(0x201))
            + sub("TPIC", p(d))
            + sub("PNAM", p(0))
            + sub("CNAM", bytes(1))
            + sub("TRDT", st.pack("<IIIB3xIB3x", 0, 0, 0, 1, 0, 0))
            + sub("NAM1", z(""))
            + sub("NAM2", z(""))
            + sub("NAM3", z(""))
            + cond(74, H + 0x1500, q)
            + cond(566, slot)
        )
        groups["DIAL"].append(
            record("DIAL", d, 0, dial)
            + group(p(d), 7, record("INFO", H + 0x3000 + offset, 0, info))
        )


def add_lines(groups, rows, out, plugin):
    for code, row in rows.items():
        who, zh, _en = row
        n = int(code)
        dial = H + 0x1000 + n
        info = H + 0x1200 + n
        body = (
            sub("PNAM", st.pack("<f", 60))
            + sub("QNAM", p(H + 0x1502))
            + sub("DATA", bytes.fromhex("00020e00"))
            + sub("SNAM", b"SCEN")
            + sub("TIFC", p(1))
        )
        line = (
            sub("ENAM", p(0x200))
            + sub("TPIC", p(dial))
            + sub("PNAM", p(0))
            + sub("CNAM", b"\0")
        )
        line += (
            sub(
                "TRDT",
                st.pack(
                    "<IIIB3xIB3x", *SPEAKING.get(n, (0, 0)), 0, 1, 0, int(n in SPEAKING)
                ),
            )
            + sub("NAM1", z(zh))
            + sub("NAM2", b"\0")
            + sub("NAM3", b"\0")
        )
        groups["DIAL"].append(
            record("DIAL", dial, 0, body)
            + group(p(dial), 7, record("INFO", info, 0, line))
        )
        vt = {
            "I": "BSIceVoice",
            "S": "DLC1SeranaVoice",
            "U": "MaleOrc",
        }[who]
        folder = out / "Sound/Voice" / plugin / vt
        folder.mkdir(exist_ok=True, parents=True)
        for path in pair(row):
            shutil.copyfile(path, folder / f"bsctalk__{info - H:08x}_1{path.suffix}")
