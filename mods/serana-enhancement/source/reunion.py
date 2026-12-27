"""Build the hunter route journal. Keep USSEP quest records, scenes and stage owners."""

import re
import struct
import sys
from pathlib import Path

from build import LOCAL, fields, record, sub, p, u, z

BOOK = LOCAL + 0x803
INTRO, PROPHECY = 0x02004E24, 0x020098CB
SCRIPTS = (
    "DLC1_QF_DLC1HunterBaseIntro_01004E24",
    "DLC1_QF_DLC1VQ03Hunter_010098CB",
    "DLC1HunterIntroBearScript",
    "DLC1VQ03HunterUpdateObjectiveScript",
)
LOG = {
    20: "哈孔把我赶出了城堡。最后一眼，我只看见瑟拉娜还站在长桌旁。我得回堡垒向伊士冉报告。",
    30: "伊士冉要我找两位老相识。索琳懂弩，甘马尔了解野兽。要对付哈孔，我们得先让他们愿意回来。",
    60: "人找齐了。该回堡垒听听伊士冉有什么打算了。",
    105: "我刚回到堡垒，伊士冉就要我跟他走。他连来人是谁都不肯说。",
    110: "瑟拉娜竟然在这里。她独自走进了一座满是吸血鬼猎人的堡垒，到底出了什么事？",
    115: "哈孔打算借预言的力量遮蔽太阳。瑟拉娜带来了卷轴，我得听听伊士冉怎么说。",
    120: "瑟拉娜和我又要一起上路了。这次我们要找一位能解读上古卷轴的先祖蛾祭司。",
    130: "线索指向龙桥镇。也许有人还记得那位途经此地的祭司。",
    132: "祭司从桥上往南走了。我们得沿路找找他留下的踪迹。",
    135: "路边有一辆翻倒的马车。得先弄清楚袭击者带走了谁。",
    140: "吸血鬼把祭司带到了上祖洞窟。我们得赶在他彻底受制于人之前找到他。",
    145: "祭司恢复了神智。我得问他是否愿意帮我们读卷轴。",
    150: "祭司已经脱险，答应去堡垒和我们会合。我要把消息告诉伊士冉。",
    160: "现在只剩最后一件事了。等祭司读完瑟拉娜带回来的上古卷轴，我们就能知道哈孔究竟在找什么。",
    200: "祭司读完了卷轴。他看见了奥丽瑞的弓，却还需要另外两份卷轴才能辨明它的下落。瑟拉娜和我还有很长的路要走。",
}
EXTRA = {
    170: "（可选）问问瑟拉娜是怎么进堡垒的",
    171: "（可选）告诉她当时如何向伊士冉交代",
    172: "（可选）问起分别后城堡里的事",
    173: "（可选）和瑟拉娜谈谈祭司的意愿",
    174: "（可选）与冰霜重逢",
    175: "等候祭司解读上古卷轴",
}


def make(quests, local):
    body = sub("EDID", z("SN03Reunion")) + sub("FULL", z("再度重逢"))
    body += sub("DNAM", struct.pack("<HBBII", 0x100, 50, 0, 0, 10)) + sub("NEXT", b"")
    for n, text in LOG.items():
        body += (
            sub("INDX", struct.pack("<HBB", n, 0, 0))
            + sub("QSDT", bytes([int(n == 200)]))
            + sub("CNAM", z(text))
        )
    aliases = set()
    for j, offset in ((INTRO, 0), (PROPHECY, 100)):
        active = False
        for k, v in fields(quests[j]):
            if k == "ANAM":
                break
            if k == "QOBJ":
                active = True
                goal = struct.unpack("<H", v)[0] + offset
                v = struct.pack("<H", goal)
            if not active:
                continue
            if k == "NNAM":
                v = local["FULL"](u(v))
                if goal == 110:
                    v = z("与瑟拉娜重逢")
            elif k == "QSTA":
                alias = u(v) + offset
                aliases.add(alias)
                v = p(alias) + v[4:]
            elif k == "CTDA" and u(v, 20) == 5:
                assert not offset and u(v, 28) == 17
            body += sub(k, v)
    for n, text in EXTRA.items():
        body += (
            sub("QOBJ", struct.pack("<H", n)) + sub("FNAM", p(0)) + sub("NNAM", z(text))
        )
    body += sub("ANAM", p(max(aliases) + 1))
    for i in sorted(aliases):
        body += (
            sub("ALST", p(i))
            + sub("ALID", z(f"SNTarget{i}"))
            + sub("FNAM", p(0x29A))
            + sub("VTCK", p(0))
            + sub("ALED", b"")
        )
    return record("QUST", BOOK, 0, body)


def adapt(text, index):
    # Change objective operations only. Keep every original fragment and property.
    owner = {2: "DLC1HunterBaseIntro", 3: "myQuest"}.get(index, "self")
    offset = 100 if index in (1, 3) else 0

    def change(m):
        method, number = m.groups()
        if method == "CompleteAllObjectives":
            return "SN03Journal.Recruited(self)"
        return f"SN03Journal.{method}({owner}, {int(number)+offset})"

    pattern = r"(?i)(?:(?:DLC1HunterBaseIntro|myQuest)\.)?(SetObjectiveDisplayed|SetObjectiveCompleted|IsObjectiveDisplayed|CompleteAllObjectives)\((\d*)(?:,1)?\)"
    parts = []
    for line in text.splitlines():
        code, sep, comment = line.partition(";")
        code = re.sub(pattern, change, code)
        assert not re.search(
            r"(?i)(?<!Journal\.)(?:SetObjectiveDisplayed|SetObjectiveCompleted|IsObjectiveDisplayed|CompleteAllObjectives)\(",
            code,
        ), code
        if index == 1 and code.strip() == "VQ04.SetStage(10)":
            parts.append("SN03Journal.Finish()")
        parts.append(code + sep + comment)
    result = "\n".join(parts) + "\n"
    assert "SN03Journal." in result
    if index == 1:
        assert result.count("SN03Journal.Finish()") == 1
    return result


def sources(game, dest):
    from appearance import MO, PROFILE

    sys.path.insert(
        0, str(Path(__file__).resolve().parents[2] / "arcane-arsenal/source")
    )
    import bsa_reference

    dirs = [MO / "overwrite"] + [
        MO / "mods" / x[1:]
        for x in (PROFILE / "modlist.txt").read_text("utf-8-sig").splitlines()
        if x.startswith("+")
    ]
    archive = next(
        d / "Unofficial Skyrim Special Edition Patch.bsa"
        for d in dirs
        if (d / "Unofficial Skyrim Special Edition Patch.bsa").exists()
    )
    for index, name in enumerate(SCRIPTS):
        if index == 1:
            data = bsa_reference.extract(
                archive, "scripts/source/" + name.lower() + ".psc"
            )
            assert b"Disabled by UDGP" in data
        else:
            data = (
                game / "SkyrimSE/Data/source/scripts" / (name + ".psc")
            ).read_bytes()
        (dest / (name + ".psc")).write_bytes(
            adapt(data.decode("latin1"), index).encode("latin1")
        )


def check(archive, rows):
    assert INTRO not in rows and PROPHECY not in rows
    kind, items = rows[BOOK]
    assert kind == "QUST" and dict(items)["FULL"] == z("再度重逢")
    goals, targets, aliases, logs, ends = {}, {}, set(), {}, []
    for k, v in items:
        if k == "INDX":
            stage = struct.unpack_from("<H", v)[0]
        elif k == "QSDT" and v[0] & 1:
            ends.append(stage)
        elif k == "CNAM":
            logs[stage] = v[:-1].decode()
        elif k == "QOBJ":
            n = struct.unpack("<H", v)[0]
            assert n not in goals
        elif k == "NNAM":
            goals[n] = v[:-1].decode()
        elif k == "QSTA":
            targets.setdefault(n, []).append(u(v))
        elif k == "ALST":
            aliases.add(u(v))
    assert logs == LOG and ends == [200]
    assert targets == {
        10: [0],
        20: [0],
        30: [3],
        40: [4],
        45: [17],
        47: [4],
        50: [5],
        60: [0],
        105: [119],
        110: [101],
        115: [119],
        125: [117],
        127: [105],
        130: [121],
        135: [128],
        140: [103],
        141: [136, 135],
        142: [103],
        145: [103],
        150: [119],
        160: [103],
    }
    assert aliases == {a for ids in targets.values() for a in ids}
    assert set(goals) == {*targets, 120, 124, 126, 132, 137, *EXTRA} and all(
        goals.values()
    )
    for name in (*SCRIPTS, "SN03Journal"):
        data = archive.read(f"Scripts/{name}.pex").lower()
        assert b"sn03journal" in data
        if name == SCRIPTS[1]:
            assert b"finish" in data and b"vq04" in data and b"pdlc1vqelder" in data
        elif name in (SCRIPTS[0], SCRIPTS[2], SCRIPTS[3]):
            assert b"finish" not in data
    print(
        f"Checked reunion journal, {len(goals)} objectives, {len(aliases)} target aliases and readout handoff"
    )
