"""Home conversations: each @ block owns a scene with resumable suffixes."""

from forms import group, p, record, st, sub, z
from cabin import H, ed
from voice import HERE
import re

OWNER = H + 0x1502
ROLES = "ISM"
# Actions, technical prompts and choices of viewpoint stay in message boxes.
MENUS = {
    **dict.fromkeys(
        [
            2,
            4,
            5,
            6,
            13,
            14,
            15,
            16,
            41,
            42,
            43,
            44,
            45,
            46,
            47,
            53,
            67,
            68,
            69,
            70,
            71,
            73,
            74,
            77,
            80,
        ],
        "I",
    ),
    **dict.fromkeys(
        [7, 8, 9, 10, 11, 12, 17, 36, 37, 38, 39, 40, 48, 49, 50, 52, 57, 66, 72, 78],
        "S",
    ),
    **dict.fromkeys([1, 3, 18, 21, 22, *range(23, 35), 51, 56], "M"),
}


def expand(spec):
    result = []
    for span in spec.split():
        ends = list(map(int, span.split("-")))
        result.extend(range(ends[0], ends[-1] + 1))
    return result


def blocks():
    code = (HERE / "BSHomeStory.psc.in").read_text("utf-8-sig")
    for spec in re.findall(r"(?m)^[ \t]*@([0-9 -]+)$", code):
        yield expand(spec)


def actor(rows, n):
    return ROLES.index(rows[str(n)][0])


def scene(index, ids, rows):
    body = ed(f"BSHScene{index}") + sub("FNAM", p(2))
    phase = (
        sub("HNAM", b"")
        + sub("NAM0", z(""))
        + sub("NEXT", b"") * 2
        + sub("WNAM", p(200))
        + sub("HNAM", b"")
    )
    body += phase * len(ids)
    roles = [actor(rows, n) for n in ids]
    for slot in sorted(set(roles)):
        body += sub("ALID", p(slot)) + sub("LNAM", p(1)) + sub("DNAM", p(0x1A))
    for i, n in enumerate(ids):
        who = roles[i]
        others = roles[i + 1 :] + roles[:i][::-1]
        target = next((v for v in others if v != who), 0xFFFFFFFF)
        # Several dinner lines address someone other than the next speaker.
        recipient = {
            249: "M",
            250: "S",
            252: "S",
            253: "M",
            254: "I",
            255: "I",
            305: "I",
            306: "M",
            313: "S",
            314: "S",
            432: "M",
        }
        if n in recipient and ROLES.index(recipient[n]) in roles:
            target = ROLES.index(recipient[n])
        if n in (108, 117, 118, 121, 297, 431):
            target = 0xFFFFFFFF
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
            + sub("DEMO", p(0))
            + sub("DEVA", p(0))
            + sub("ANAM", b"")
        )
    return (
        body + sub("NEXT", b"") + sub("PNAM", p(OWNER)) + sub("INAM", p(len(ids))) + sub("VNAM", p(3) * 4)
    )


def options():
    for line in (HERE / "choices.txt").read_text("utf-8-sig").splitlines():
        if not line:
            continue
        key, _, *answers = line.split("|")
        q = int(key)
        if q in MENUS:
            assert len(answers) <= 8
            for i, title in enumerate(answers):
                yield q, i, title, ROLES.index(MENUS[q])


def cond(fn, arg, value=1):
    return sub("CTDA", st.pack("<IfIIIIII", 0, value, fn, arg, 0, 0, 0, 0xFFFFFFFF))


# Use the running BSH controller, not the temporary scene cast. Keep the old
# manual topic IDs and reserve the adjacent slot for the blocking greeting.
INVITES = ((0x31D0, "Plans", 1), (0x31D1, "Invite", 2))


def add_invitations(groups, rows):
    owner = H + 0x80F
    for n, name, flag in INVITES:
        info, branch, dial = H + n, H + n + 0x400, H + n + 0x800
        groups["DLBR"].append(record("DLBR", branch, 0,
            ed("BSH" + name + "Branch") + sub("QNAM", p(owner)) + sub("TNAM", p(0))
            + sub("DNAM", p(flag)) + sub("SNAM", p(dial))))
        topic = (ed(name) + sub("FULL", z("你接下来有什么打算？"))
                 + sub("PNAM", st.pack("<f", 100)) + sub("BNAM", p(branch))
                 + sub("QNAM", p(owner)) + sub("DATA", p(0)) + sub("SNAM", b"CUST")
                 + sub("TIFC", p(1)))
        body = sub("ENAM", p(0x200)) + sub("TPIC", p(dial)) + sub("PNAM", p(0)) + sub("CNAM", bytes(1))
        for pos in range(1, 4):
            body += (sub("TRDT", st.pack("<IIIB3xIB3x", 0, 0, 0, pos, 0, 0))
                     + sub("NAM1", z(rows[str(100 + pos)][1])) + sub("NAM2", bytes(1)) + sub("NAM3", bytes(1)))
        body += cond(72, 0x03000805) + cond(74, H + 0x1505)
        if flag == 2:
            body += cond(74, H + 0x1506)
        groups["DIAL"].append(record("DIAL", dial, 0, topic) + group(p(dial), 7, record("INFO", info, 0, body)))


def add_dialogue(groups, rows):
    add_invitations(groups, rows)
    def add(k, n, data):
        groups[k].append(record(k, H + n, 0, data))

    owner = (
        ed("BSHTalk")
        + sub("DNAM", st.pack("<HBBII", 0x8010, 85, 0, 0, 0))
        + sub("NEXT", b"")
        + sub("ANAM", p(3))
    )
    for i, name in enumerate(["Ice", "Serana", "Mother"]):
        owner += (
            sub("ALST", p(i))
            + sub("ALID", z(name))
            + sub("FNAM", p(0x282))
            + sub("VTCK", p(0))
            + sub("ALED", b"")
        )
    add("QUST", 0x1502, owner)
    for n in [0x1500, 0x1501, 0x1503, 0x1504, 0x1505, 0x1506, 0x1507, *(0x1600 + int(k) for k in rows)]:
        add("GLOB", n, ed(f"BSHState{n}") + sub("FNAM", b"f") + sub("FLTV", p(0)))
    index = 0
    for ids in blocks():
        for pos in range(len(ids)):
            add("SCEN", 0x2000 + index, scene(index, ids[pos:], rows))
            index += 1
    assert index < 0x1000
    for q, i, title, slot in options():
        offset = q * 8 + i
        b = H + 0x3400 + offset
        d = H + 0x3800 + offset
        tag = f"BSHPick{offset}"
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
