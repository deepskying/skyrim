"""Build a separate incremental Winterhold plugin without editing base masters."""

import re
import shutil
import subprocess
import zipfile
from collections import defaultdict

from record import HERE, read

import models  # isort: skip
from bsc_dialogue import add_dialogue, add_lines  # isort: skip

from cabin import H, ed, full
from forms import GAME, fields, get, group, p, record, records, st, sub, z
from home_dialogue import expand
from package import count, ws
from speech import lips, pair

from performance import reaction_script

VERSION = "1.1.0"
ROOT = HERE.parent / "build/college"
OUT = ROOT / ("package-" + VERSION)
NAME = "BSCollege.esp"
ARCHIVE = ROOT.parent / f"BingShuang-College-{VERSION}.zip"
CAST = "ISU"
BOOKS = [
    line.split("|") for line in (HERE / "books.txt").read_text("utf-8-sig").splitlines()
]
MENUS = [
    line.split("|") for line in (HERE / "menus.txt").read_text("utf-8-sig").splitlines()
]
SCRIPT = (HERE / "BSCStory.psc.in").read_text("utf-8-sig")
PATTERN = r"(?m)^([ \t]*)@([0-9 -]+)$"
GOALS = {
    10: "与冰霜、瑟拉娜一同前往冬堡",
    20: "带两人走进学院藏书馆，靠近乌拉格",
    30: "走近藏书馆西南弧墙的书架，寻找三份研究记录",
    31: "沿西侧书架向北，去西北角取回恢复系法师的遗稿",
    32: "在藏书馆靠近冰霜，把四份资料交给她",
    40: "给冰霜一小时核对笔记，随后与同伴在藏书馆中央的圆桌旁会合",
    50: "向乌拉格或其他知情人打听先祖祭司的下落，回藏书馆与两人碰面",
    60: "与两人回到学院庭院，听听冰霜今后的打算",
    70: "与冰霜和瑟拉娜一起走向冬堡石桥",
    80: "与瑟拉娜一起寻找先祖祭司",
    81: "向获救的先祖祭司请教时间与永生的关系",
    90: "调查纯血吸血鬼的血液记录",
    91: "寻找精通灵魂魔法的学者",
    92: "探索时间魔法与永生之间的联系",
}


def blocks():
    for _, spec in re.findall(PATTERN, SCRIPT):
        yield expand(spec)


def picks():
    for key, role, _, *opts in MENUS:
        if role in CAST:
            for i, opt in enumerate(opts):
                yield int(key), i, opt, CAST.index(role)


def compile_script(rows, draft=False):
    cursor = 0

    def replace(m):
        nonlocal cursor
        indent = m[1]
        ids = expand(m[2])
        lines = [f"resetLine({i})" for i in ids]
        for pos, n in enumerate(ids):
            row = rows[str(n)]
            dur = 1 if draft else lips.duration(pair(row)[0]) + 0.46
            actor = {"I": "ice", "S": "serana", "U": "urag"}[row[0]]
            roles = {rows[str(k)][0] for k in ids[pos:]}
            flags = ",".join(str(k in roles) for k in CAST)
            lines.append(f"speak({actor},{n},{dur:.3f},{cursor},{flags})")
            cursor += 1
        lines.append("closeBlock()")
        return "\n".join(indent + s for s in lines)

    actors = "\n".join(
        f"    If id=={n}\n        return {a}\n    EndIf"
        for n, r, *_ in MENUS
        if (a := {"I": "ice", "S": "serana"}.get(r))
    )
    code = re.sub(PATTERN, replace, SCRIPT).replace("    ;ACTORS", actors)
    code = code.replace("    ;REACTIONS", reaction_script(rows))
    assert {str(i) for block in blocks() for i in block} == set(rows)
    assert {v[0] for v in MENUS} == set(re.findall(r"ask\((\d+)\)", SCRIPT))
    src = ROOT / "BSCStory.psc"
    dest = ROOT / "draft" if draft else OUT / "Scripts"
    dest.mkdir(parents=True, exist_ok=True)
    src.write_text(code, encoding="utf8")
    ck = GAME / "TOOLS/+creation kit"
    inc = ";".join(
        map(str, [ROOT, GAME / "SkyrimSE/Data/Scripts", ck / "Data/Source/Scripts"])
    )
    subprocess.run(
        [
            str(ck / "Papyrus Compiler/PapyrusCompiler.exe"),
            "BSCStory",
            "-i=" + inc,
            "-o=" + str(dest),
            "-f=" + str(ck / "Data/Source/Scripts/TESV_Papyrus_Flags.flg"),
        ],
        check=True,
    )


def content(groups):
    def add(k, i, b):
        groups[k].append(record(k, H + i, 0, b))

    vm = (
        st.pack("<HHH", 5, 2, 1)
        + ws("BSCStory")
        + bytes(3)
        + st.pack("<BH", 2, 0)
        + ws("")
        + bytes(2)
    )
    q = (
        ed("BSC")
        + sub("VMAD", vm)
        + full("永生之血")
        + sub("DNAM", st.pack("<HBBII", 0x8011, 65, 0, 0, 0))
        + sub("NEXT", b"")
    )
    for n, label in GOALS.items():
        q += sub("QOBJ", st.pack("<H", n)) + sub("FNAM", p(0)) + sub("NNAM", z(label))
    add("QUST", 0x80F, q + sub("ANAM", p(0)))
    for i, role in enumerate(["Ice", "Serana"]):
        add(
            "GLOB",
            0x810 + i,
            ed("BSCBond" + role) + sub("FNAM", b"f") + sub("FLTV", p(0)),
        )
    for key, _, desc, *answers in [
        *MENUS,
        ["160", "-", BOOKS[4][-1], "合上书，看看冰霜的反应。"],
    ]:
        add(
            "MESG",
            0x1400 + int(key),
            ed("BSCAsk" + key)
            + sub("DESC", z(desc))
            + sub("INAM", p(0))
            + sub("DNAM", p(1))
            + b"".join(sub("ITXT", z(a)) for a in answers),
        )
    template = next(
        list(fields(b)) for k, j, f, b in records(get("BOOK")) if j == 0x1AD06
    )
    for i, (title, *parts) in enumerate(BOOKS):
        data = {
            "CNAM": z(""),
            "EDID": z(f"BSCBook{i}"),
            "FULL": z(title),
            "DESC": z("\n\n".join(parts)),
            "DATA": st.pack("<IIIf", 0, 0xFFFFFFFF, 0, 0),
        }
        add("BOOK", 0x900 + i, b"".join(sub(k, data.get(k, v)) for k, v in template))
    models.create(OUT)
    for i in range(6):
        mesh = [0, 1, 2, 3, 3, 4][i]
        add(
            "STAT",
            0x920 + i,
            ed(f"BSCStudy{i}")
            + sub("OBND", st.pack("<6h", -14, -14, -2, 14, 14, 18))
            + sub("MODL", z(f"BSCollege\\Study{mesh}.nif"))
            + sub("DNAM", bytes(8)),
        )


def build():
    rows = read()
    compile_script(rows)
    groups = defaultdict(list)
    content(groups)
    add_dialogue(groups, rows, blocks, picks)
    add_lines(groups, rows, OUT, NAME)
    order = ["GLOB", "BOOK", "STAT", "DIAL", "QUST", "DLBR", "SCEN", "MESG"]
    assert set(order) == set(groups)
    body = b"".join(group(k.encode(), 0, b"".join(groups[k])) for k in order)
    head = sub("HEDR", st.pack("<fII", 1.7, count(body), 0x3C00)) + sub(
        "CNAM", z("BingShuang College " + VERSION)
    )
    for master in ("Skyrim.esm", "Dawnguard.esm"):
        head += sub("MAST", z(master)) + sub("DATA", bytes(8))
    (OUT / NAME).write_bytes(record("TES4", 0, 0, head) + body)
    (OUT / "SEQ").mkdir(exist_ok=True)
    (OUT / "SEQ/BSCollege.seq").write_bytes(p(H + 0x80F))
    native = OUT / "SKSE/Plugins"
    native.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(
        HERE.parent / "native/build/windows/x64/release/BSCollege.dll",
        native / "BSCollege.dll",
    )
    with zipfile.ZipFile(ARCHIVE, "w", zipfile.ZIP_DEFLATED, compresslevel=4) as a:
        for f in sorted(OUT.rglob("*")):
            if f.is_file():
                a.write(f, f.relative_to(OUT).as_posix())
    print(ARCHIVE, ARCHIVE.stat().st_size)


if __name__ == "__main__":
    build()
