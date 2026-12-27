"""Localize the stock quest records without replacing any Dawnguard fragments."""

import struct as st
import reunion
from build import LOCAL, fields, records, record, sub, u, p, z

AWAKE, HOME = 0x0200352A, 0x02002F65
NOTE, STANCE = LOCAL + 0x801, LOCAL + 0x802
TITLES = {AWAKE: "沉睡千年", HOME: "血脉归寻"}
NOTE_TITLE = "沾血的手令"
NOTE_TEXT = """<font face='$HandwrittenFont'>守住入口。

让那个警戒者继续翻他的书。等他弄清楚石台上那些沟槽是做什么的，再把他带过桥来。

有件事我不想说第三遍。我们要找的是封在里面的那个人。谁敢为了几件陪葬品拿斧子去劈石棺，我就先把谁装进去。

还有，别再派人回来问那个人叫什么。上面没说，我也没问。</font>"""

# Keep vanilla 30 and 40, including their conditional map targets.
OBJECTIVES = {
    10: "前往幽窟地穴",
    15: "深入幽窟地穴",
    16: "（可选）搜查入口的吸血鬼，阅读《沾血的手令》",
    17: "调查大厅中央的石台",
    19: "解开石棺的封印",
    30: "查明吸血鬼来幽窟地穴的目的",
    40: "与神秘的女子交谈",
    41: "弄清神秘女子的身份",
    42: "决定是否护送她回家",
    51: "（可选）初醒之际 · 问问她是否安好",
    52: "（可选）敌友难辨 · 询问吸血鬼为何寻找她",
    53: "（可选）古卷之谜 · 问起她背上的上古卷轴",
    54: "（可选）身世成谜 · 询问她为何被封印",
    55: "（可选）猎人与血 · 告诉她谁派我来",
    56: "（可选）沾血的手令 · 向她提起那张手令",
}
LOGS = {
    10: "伊士冉说，袭击警戒者之家的吸血鬼正在幽窟地穴里搜寻什么。他要我去一趟，查清他们的目的。",
    15: "我在幽窟地穴的入口撞见了吸血鬼。守在这里的只有几个，其他人去了哪里？我得往深处看看。",
    17: "地穴深处还有一座大厅。吸血鬼把一个警戒者带到了这里。大厅中央那座石台，值得过去仔细看看。",
    19: "我按下机关，尖刺扎穿了手掌。血沿着石台的沟槽流动，紫色的光却在半途断了。也许那些火盆能把断开的纹路接起来。",
    20: "石棺里竟然躺着一个年轻女子。她醒了，站得还不太稳。我得先问清楚她是谁。",
    40: "我从石棺里救出了一个年轻女子。还有些话没问完，我得回去找她。",
}
ENDINGS = (
    "她叫瑟拉娜。吸血鬼们一路找到这里，很可能就是为了她。我答应送她回家，路上也许能问清他们的打算。",
    "她叫瑟拉娜。她刚从石棺里醒来，连站稳都有些吃力。我答应送她回家。伊士冉那边，等我平安送到她再说。",
    "她叫瑟拉娜，是个吸血鬼。我答应送她回家，但我还没打算把后背交给她。到了那里，也许就能弄清这群吸血鬼的目的。",
)


HOME_EXTRA = {
    11: "护送瑟拉娜前往北岸",
    12: "乘船前往沃基哈尔城堡",
    13: "与瑟拉娜一同进堡",
    14: "听听哈孔如何迎接女儿",
    15: "决定是否接受哈孔的赠礼",
    21: "（可选）问起岸边的小船",
    22: "（可选）在门口询问她是否需要陪伴",
    23: "（可选）问起她在城堡里的称呼",
}
HOME_LOG = {
    5: "她说她叫瑟拉娜，家在天际北岸外的一座岛上。她背上的卷轴引来了那么多吸血鬼，我得亲自送她回去。",
    20: "哈孔开口要赐我他的血。瑟拉娜站在一旁。这一路上我们谈过许多事，唯独没料到，我会在这里决定自己往后究竟是什么人。",
}


GUARD = p(15)
GUARD_REF = p(0x02002F6D)
MARKER = ("QSTA", GUARD + p(0))


def marker_condition(note):
    # GetItemCount(note) == 0 on PlayerRef. Stop pointing at the corpse after looting.
    return ("CTDA", st.pack("<IfIIIIII", 0, 0, 47, note, 0, 2, 0x14, 0xFFFFFFFF))


def guard_orders(items, note=NOTE):
    """Add the orders to Vampire1's inventory without replacing its vanilla items."""
    result = list(items)
    start = result.index(("ALST", GUARD))
    end = result.index(("ALED", b""), start)
    assert ("ALFR", GUARD_REF) in result[start:end]
    count = result.index(("COCT", p(1)), start, end)
    assert result[count + 1][0] == "CNTO"
    result[count] = ("COCT", p(2))
    result.insert(count + 2, ("CNTO", p(note) + p(1)))
    obj = result.index(("QOBJ", st.pack("<H", 16)))
    assert result[obj + 2][0] == "NNAM" and result[obj + 3][0] == "QOBJ"
    result[obj + 2 : obj + 3] = [
        ("NNAM", z(OBJECTIVES[16])), MARKER, marker_condition(note)
    ]
    return result


def objective(index, texts=OBJECTIVES):
    return (
        sub("QOBJ", st.pack("<H", index))
        + sub("FNAM", p(0))
        + sub("NNAM", z(texts[index]))
    )


def override(j, body, local):
    out = bytearray()
    stage = obj = None
    for k, v in fields(body):
        if k == "FULL":
            v = z(TITLES[j])
        elif k == "INDX":
            stage = st.unpack_from("<H", v)[0]
        elif k == "QSDT" and j == AWAKE and stage in (15, 17, 19, 20):
            out += sub(k, v) + sub("CNAM", z(LOGS[stage]))
            continue
        elif k == "CNAM":
            if j == AWAKE and stage == 200:
                # Keep VMAD item zero unconditional: the achievement, Stop and
                # VQ02 handoff must run regardless of the journal variant.
                for stance, text in enumerate(ENDINGS):
                    condition = st.pack(
                        "<IfIIIIII", 0, stance, 74, STANCE, 0, 0, 0, 0xFFFFFFFF
                    )
                    out += (
                        sub("QSDT", bytes(1))
                        + sub("CTDA", condition)
                        + sub("CNAM", z(text))
                    )
                continue
            texts = LOGS if j == AWAKE else HOME_LOG
            v = z(texts[stage]) if stage in texts else local["CNAM"](u(v))
        elif k == "QOBJ":
            obj = st.unpack("<H", v)[0]
            if j == HOME and obj in (20, 30):
                for index in HOME_EXTRA:
                    if obj - 10 < index < obj:
                        out += objective(index, HOME_EXTRA)
            if j == AWAKE and obj == 30:
                for index in OBJECTIVES:
                    if index < 30:
                        out += objective(index)
        elif k == "NNAM":
            v = z(OBJECTIVES[obj]) if j == AWAKE else local["FULL"](u(v))
        elif j == AWAKE and k == "ANAM":
            for index in OBJECTIVES:
                if index > 40:
                    out += objective(index)
        out += sub(k, v)
    if j == AWAKE:
        return b"".join(sub(k, v) for k, v in guard_orders(fields(bytes(out))))
    return bytes(out)


def add(groups, master, local):
    originals = {}
    for t, j, flags, body in records(master):
        if t == "QUST" and j in (reunion.INTRO, reunion.PROPHECY):
            originals[j] = body
        if t == "QUST" and j in TITLES:
            groups[t].append(record(t, j, flags, override(j, body, local)))
        elif t == "BOOK" and j == 0x020126C5:
            # Reuse a Dawnguard paper note model and inventory art only.
            text = {
                "EDID": "SN01Orders",
                "FULL": NOTE_TITLE,
                "DESC": NOTE_TEXT,
                "CNAM": "",
            }
            parts = b"".join(
                sub(k, z(text[k]) if k in text else v) for k, v in fields(body)
            )
            groups[t].append(record(t, NOTE, 0, parts))
    groups["QUST"].append(reunion.make(originals, local))
    groups["GLOB"].append(
        record(
            "GLOB",
            STANCE,
            0,
            sub("EDID", z("SN01Stance")) + sub("FNAM", b"f") + sub("FLTV", p(0)),
        )
    )


def check(rows):
    from dialogue import GAME

    original = {
        j: list(fields(b))
        for t, j, _, b in records((GAME / "SkyrimSE/Data/Dawnguard.esm").read_bytes())
        if t == "QUST" and j in TITLES
    }
    assert rows[NOTE][0] == "BOOK" and dict(rows[NOTE][1])["DESC"] == z(NOTE_TEXT)
    assert rows[STANCE][0] == "GLOB" and dict(rows[STANCE][1])["FLTV"] == p(0)
    for j, title in TITLES.items():
        kind, items = rows[j]
        assert kind == "QUST" and dict(items)["FULL"] == z(title)
        base = original[j]
        if j == AWAKE:
            items = list(items)
            pos = items.index(("QOBJ", st.pack("<H", 16))) + 3
            assert items[pos : pos + 2] == [MARKER, marker_condition(NOTE)]
            del items[pos : pos + 2]
            guard = items.index(("ALST", GUARD))
            count = items.index(("COCT", p(2)), guard, items.index(("ALED", b""), guard))
            assert items.pop(count + 2) == ("CNTO", p(NOTE) + p(1))
            items[count] = ("COCT", p(1))
        for key in ("VMAD", "DNAM", "INDX", "QSTA"):
            assert [v for k, v in items if k == key] == [v for k, v in base if k == key]
        assert (
            items[items.index(next(x for x in items if x[0] == "ANAM")) :]
            == base[base.index(next(x for x in base if x[0] == "ANAM")) :]
        )
        assert all(
            v.endswith(b"\0") and v[:-1].decode("utf8")
            for k, v in items
            if k in ("FULL", "NNAM", "CNAM")
        )
        if j == HOME:
            assert [st.unpack("<H", v)[0] for k, v in items if k == "QOBJ"] == sorted(
                [10, 20, 30, *HOME_EXTRA]
            )
            assert all(("NNAM", z(text)) in items for text in HOME_EXTRA.values())
            assert [v for k, v in items if k == "CTDA"] == [
                v for k, v in base if k == "CTDA"
            ]
            continue
        goals = {}
        texts = []
        for key, v in items:
            if key == "QOBJ":
                n = st.unpack("<H", v)[0]
                assert n not in goals
            if key == "NNAM":
                goals[n] = v[:-1].decode()
            if key == "CNAM":
                texts.append(v[:-1].decode())
        assert goals == OBJECTIVES
        assert texts == [*LOGS.values(), *ENDINGS]
        conditions = [v for k, v in items if k == "CTDA"]
        assert [v for k, v in base if k == "CTDA"] == conditions[3:]
        assert [st.unpack("<IfIIIIII", v) for v in conditions[:3]] == [
            (0, i, 74, STANCE, 0, 0, 0, 0xFFFFFFFF) for i in range(3)
        ]
        # The fragment indexed by the original VMAD remains item zero.
        stage = items.index(("INDX", st.pack("<HBB", 200, 4, 0)))
        assert items[stage + 1 : stage + 3] == [("QSDT", b"\1"), ("QSDT", b"\0")]
    print(
        "Checked Dawnguard quest titles, original scripts, aliases, stages, markers and 15 objectives"
    )
