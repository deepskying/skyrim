import re
import shutil
import subprocess

from forms import GAME
from speech import lips, pair, trim
from voice import HERE, WORK, read

from home_dialogue import expand, MENUS, ROLES

VERSION = "3.0.4"
OUT = WORK / f"data-{VERSION}"


def compile_story():
    trim()
    rows = read()

    cursor = 0

    def convert(m):
        nonlocal cursor
        indent = m[1]
        ids = expand(m[2])
        output = [f"{indent}resetLine({n})" for n in ids]
        for pos, i in enumerate(ids):
            row = rows[str(i)]
            dur = lips.duration(pair(row)[0])
            actor = {"I": "ice", "M": "mother", "S": "serana"}[row[0]]
            roles = set(rows[str(n)][0] for n in ids[pos:])
            flags = ",".join(str(r in roles) for r in ROLES)
            output.append(
                f"{indent}speak({actor}, {i}, {dur + 0.46:.3f}, {cursor}, {flags})"
            )
            cursor += 1
        output.append(f"{indent}closeBlock()")
        return "\n".join(output)

    code = re.sub(
        r"(?m)^([ \t]*)@([0-9 -]+)$",
        convert,
        (HERE / "BSHomeStory.psc.in").read_text("utf-8-sig"),
    )
    code = code.replace(
        ";MENU_ACTORS",
        "\n".join(
            "    If "
            + " || ".join(f"id=={q}" for q, role in MENUS.items() if r == role)
            + "\n        return "
            + a
            + "\n    EndIf"
            for r, a in zip(ROLES, ["ice", "serana", "mother"])
        ),
    )
    ck = GAME / "TOOLS/+creation kit"
    scripts = OUT / "Scripts"
    scripts.mkdir(parents=True, exist_ok=True)
    src = WORK / "BSHomeStory.psc"
    src.write_text(code, encoding="utf8")
    shutil.copyfile(HERE / "BSHSignal.psc", WORK / "BSHSignal.psc")
    inc = ";".join(
        map(str, [WORK, HERE.parents[1] / "companion-core/scripts", GAME / "SkyrimSE/Data/Scripts", ck / "Data/Source/Scripts"])
    )
    for name in ("BSHSignal", "BSHomeStory"):
        subprocess.run(
            [
                str(ck / "Papyrus Compiler/PapyrusCompiler.exe"),
                name,
                "-i=" + inc,
                "-o=" + str(scripts),
                "-f=" + str(ck / "Data/Source/Scripts/TESV_Papyrus_Flags.flg"),
            ],
            check=True,
        )


if __name__ == "__main__":
    compile_story()
