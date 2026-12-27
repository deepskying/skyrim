import re
import shutil
import subprocess

from forms import GAME
from speech import lips, pair, trim
from voice import HERE, WORK, read

VERSION = "2.5.0"
OUT = WORK / f"data-{VERSION}"


def compile_story():
    trim()
    rows = read()

    def convert(m):
        indent = m[1]
        output = []
        for span in m[2].split():
            ends = list(map(int, span.split("-")))
            for i in range(ends[0], ends[-1] + 1):
                row = rows[str(i)]
                dur = lips.duration(pair(row)[0])
                actor = {"I": "ice", "M": "mother", "S": "serana"}[row[0]]
                output.append(f"{indent}speak({actor}, {i}, {dur + 0.46:.3f})")
        return "\n".join(output)

    code = re.sub(
        r"(?m)^([ \t]*)@([0-9 -]+)$",
        convert,
        (HERE / "BSHomeStory.psc.in").read_text("utf-8-sig"),
    )
    ck = GAME / "TOOLS/+creation kit"
    scripts = OUT / "Scripts"
    scripts.mkdir(parents=True, exist_ok=True)
    src = WORK / "BSHomeStory.psc"
    src.write_text(code, encoding="utf8")
    shutil.copyfile(HERE / "BSHSignal.psc", WORK / "BSHSignal.psc")
    inc = ";".join(
        map(str, [WORK, GAME / "SkyrimSE/Data/Scripts", ck / "Data/Source/Scripts"])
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
