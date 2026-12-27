import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "home"))
import voice


def read():
    rows = {}
    for line in (HERE / "college.lines").read_text("utf-8-sig").splitlines():
        key, who, zh, en = line.split("|")
        assert key not in rows and who in "ISU" and en and zh
        rows[key] = (who, zh, en)
    return rows


if __name__ == "__main__":
    voice.generate(read)
