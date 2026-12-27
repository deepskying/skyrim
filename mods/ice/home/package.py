from home_dialogue import INVITES, add_dialogue
import collections
import re
import shutil
import zipfile

import geometry
from cabin import H, create, ed, full
from forms import group, p, record, st, sub, u, z
from papyrus import OUT, VERSION, compile_story
from speech import pair
from voice import HERE, WORK, read

archive = WORK.parent / f"BingShuang-Home-{VERSION}.zip"


def ws(name):
    return st.pack("<H", len(name)) + name.encode()


def quest(i, key, title, objectives):
    vm = b""
    if i == 0x80F:
        data = (
            st.pack("<HHH", 5, 2, 1)
            + ws("BSHomeStory")
            + bytes(3)
            + st.pack("<BH", 2, 0)
            + ws("")
            + bytes(2)
        )
        vm = sub("VMAD", data)
    body = (
        ed(key)
        + vm
        + (full(title) if title else b"")
        + sub("DNAM", st.pack("<HBBII", 0x8011, 65, 0, 0, 0))
        + sub("NEXT", b"")
    )
    for n, txt in objectives.items():
        body += sub("QOBJ", st.pack("<H", n)) + sub("FNAM", p(0)) + sub("NNAM", z(txt))
        # One active objective per journal. Soul gems have no fixed source.
        if n != 141:
            body += sub("QSTA", p(0) + p(0))
    body += sub("ANAM", p(int(bool(objectives))))
    if objectives:
        body += (
            sub("ALST", p(0))
            + sub("ALID", z("HomeDestination"))
            + sub("FNAM", p(0x282))
            + sub("VTCK", p(0))
            + sub("ALED", b"")
        )
    return record("QUST", H + i, 0, body)


def count(blob):
    i = total = 0
    while i < len(blob):
        n = u(blob, i + 4)
        if blob[i : i + 4] == b"GRUP":
            total += count(blob[i + 24 : i + n])
            i += n
        else:
            i += 24 + n
        total += 1
    assert i == len(blob)
    return total


def build():
    compile_story()
    geometry.make(OUT)
    groups = collections.defaultdict(list)
    create(groups)
    groups["QUST"] = [
        quest(
            0x800,
            "BSHFirst",
            "灯下留客",
            {
                10: "陪冰霜前往裂谷城南部的山中小屋",
                20: "在小屋睡到次日清晨（4 至 12 点）",
            },
        ),
        quest(
            0x801,
            "BSHSecond",
            "共鸣冰晶",
            {
                100: "回到山中小屋，听听冰霜的发现",
                110: "和大家共进晚餐",
                120: "私下与冰霜的母亲谈谈",
                130: "商量今晚的床铺",
                140: "留宿一晚，睡到次日清晨（4 至 12 点）",
                141: "临行守望：收集三十颗已充能的大灵魂石",
                142: "回到山中小屋，把三十颗已充能的大灵魂石交给冰霜",
                143: "留在小屋，见证冰霜和瑟拉娜共同改良结界",
                144: "看看冰霜母亲的身体状况",
                150: "走出小屋，沿山路离开门前一段距离，与同伴下山",
            },
        ),
        quest(0x80F, "BSH", "", {}),
    ]
    for i, name in [
        (0xA00, "BSHWatchShot"),
        (0x802, "BSHomeMode"),
        (0x803, "BSHomeSample"),
    ]:
        groups["GLOB"].append(
            record("GLOB", H + i, 0, ed(name) + sub("FNAM", b"f") + sub("FLTV", p(0)))
        )
    for line in (HERE / "choices.txt").read_text("utf-8-sig").splitlines():
        if not line:
            continue
        n, desc, *opts = line.split("|")
        assert 1 <= len(opts) <= 10
        data = (
            ed("BSHChoice" + n)
            + sub("DESC", z(desc))
            + sub("INAM", p(0))
            + sub("DNAM", p(1))
        )
        groups["MESG"].append(
            record(
                "MESG",
                H + 0x1400 + int(n),
                0,
                data + b"".join(sub("ITXT", z(opt)) for opt in opts),
            )
        )
    src = (WORK / "BSHomeStory.psc").read_text("utf8")
    spoken = set(re.findall(r"speak\(\w+, (\d+),", src))
    rows = read()
    add_dialogue(groups, rows)
    print("reserve:", sorted(set(rows) - spoken))
    assert spoken == set(rows)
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
            sub("TRDT", st.pack("<IIIB3xIB3x", 0, 0, 0, 1, 0, 0))
            + sub("NAM1", z(zh))
            + sub("NAM2", b"\0")
            + sub("NAM3", b"\0")
        )
        groups["DIAL"].append(
            record("DIAL", dial, 0, body)
            + group(p(dial), 7, record("INFO", info, 0, line))
        )
        vt = {"I": "BSIceVoice", "S": "DLC1SeranaVoice", "M": "FemaleOldKindly"}[who]
        folder = OUT / "Sound/Voice/BSHome.esp" / vt
        folder.mkdir(exist_ok=True, parents=True)
        for path in pair(row):
            shutil.copyfile(
                path, folder / f"bshtalk__{info - H:08x}_1{path.suffix}"
            )
    for n, name, _ in INVITES:
        for pos in range(1, 4):
            for ext in ("wav", "lip"):
                src = OUT / "Sound/Voice/BSHome.esp/BSIceVoice" / f"bshtalk__{0x1200+100+pos:08x}_1.{ext}"
                for voice in ("BSIceVoice", "FemaleYoungEager"):
                    dest = src.parent.parent / voice / f"bsh_{name.lower()}_{n:08x}_{pos}.{ext}"
                    dest.parent.mkdir(exist_ok=True)
                    shutil.copyfile(src, dest)
    order = [
        "GLOB",
        "MISC",
        "STAT",
        "NAVI",
        "NPC_",
        "CELL",
        "WRLD",
        "DIAL",
        "QUST",
        "DLBR",
        "SCEN",
        "MESG",
    ]
    assert set(groups) == set(order)
    body = b"".join(group(k.encode(), 0, b"".join(groups[k])) for k in order)
    head = sub("HEDR", st.pack("<fII", 1.7, count(body), 0x3C00)) + sub(
        "CNAM", z("BingShuang Home " + VERSION)
    )
    for master in ("Skyrim.esm", "Dawnguard.esm", "CompanionCore.esm", "Ice.esp"):
        head += sub("MAST", z(master)) + sub("DATA", bytes(8))
    (OUT / "BSHome.esp").write_bytes(record("TES4", 0, 0, head) + body)
    (OUT / "SEQ").mkdir(exist_ok=True)
    (OUT / "SEQ/BSHome.seq").write_bytes(
        b"".join(p(H + i) for i in [0x800, 0x801, 0x80F])
    )
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=4) as a:
        for f in sorted(OUT.rglob("*")):
            if f.is_file():
                a.write(f, f.relative_to(OUT).as_posix())
    print(archive, archive.stat().st_size)


if __name__ == "__main__":
    build()
