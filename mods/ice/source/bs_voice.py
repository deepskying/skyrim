"""Compile the E2 takes using the shared offline FaceFX pipeline."""

from pathlib import Path
import sys
import shutil
from concurrent.futures import ThreadPoolExecutor

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / "build/BS00"
sys.path.append(str(ROOT.parent / "serana-enhancement/source"))
import lips

lips.BUILD = WORK
lips.CACHE = WORK / "lips"
lips.TAKES = WORK / "takes"
TAKES = Path("D:/-dev-/VoiceStudio/output/BingShuang-Prologue-E2/wav")
LINES = {}
for line in (ROOT / "story/Voice-Prologue.md").read_text("utf8").splitlines():
    if line.startswith("| BS00-"):
        key, cn, en = line.strip("| ").split(" | ")
        LINES[int(key[5:])] = cn, en
assert sorted(LINES) == list(range(1, 113))
SERANA = set()
for line in (ROOT / "story/Voice-BS00-Gift.md").read_text("utf8").splitlines():
    if line.startswith("| BS00-"):
        key, role, cn, en = line.strip("| ").split(" | ")
        num = int(key[5:])
        if role != "E2":
            SERANA.add(num)
        LINES[num] = cn, en
assert sorted(LINES) == list(range(1, 136))


for line in (ROOT / "story/Voice-Ice.md").read_text("utf8").splitlines():
    if line.startswith("| BS00-"):
        key, cn, en = line.strip("| ").split(" | ")
        LINES[int(key[5:])] = cn, en
assert sorted(LINES) == list(range(1, 165))


for line in (ROOT / "story/Voice-Road.md").read_text("utf8").splitlines():
    if line.startswith("| BS00-"):
        key, cn, en = line.strip("| ").split(" | ")
        LINES[int(key[5:])] = cn, en
assert sorted(LINES) == list(range(1, 176)) + list(range(228, 234))


for line in (ROOT / "story/Voice-Family.md").read_text("utf8").splitlines():
    if line.startswith("| BS00-"):
        key, cn, en = line.strip("| ").split(" | ")
        LINES[int(key[5:])] = cn, en
assert sorted(LINES) == list(range(1, 209)) + list(range(228, 234))


for line in (ROOT / "story/Voice-Promise.md").read_text("utf8").splitlines() + (
    ROOT / "story/Voice-Accord.md"
).read_text("utf8").splitlines():
    if line.startswith("| BS00-"):
        key, role, cn, en = line.strip("| ").split(" | ")
        num = int(key[5:])
        if role != "E2":
            SERANA.add(num)
        LINES[num] = cn, en
assert sorted(LINES) == list(range(1, 234))
PROBE = {
    8, 9, 18, 19, 24, 25, 26, 32, 33, 36, 37, 38,
    39, 40, 46, 47, 48, 49, 50, 51, 53, 54, 55, 62,
    70, 71, 72, 73, 76, 78, 81, 82, 85, 113, 118, 123,
    124, 132, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 213,
    214, 222, 228, 229, 230, 231, 232, 233,
}


def pair(i):
    key = f"BS00-{i:03}"
    lips.TAKES.mkdir(exist_ok=True, parents=True)
    dest = lips.TAKES / f"SN01-{key}.wav"
    source = TAKES if i <= 112 else TAKES.parent / "gift/wav"
    if i >= 136:
        source = TAKES.parent / "IceDaily/wav"
    if i >= 165:
        source = TAKES.parent / "Road221/wav"
    if i >= 176:
        source = TAKES.parent / "Family230/wav"
    if i >= 209:
        source = TAKES.parent / "Promise/wav"
    if i >= 223:
        source = TAKES.parent / "Accord/wav"
    if i in PROBE:
        source = WORK / "probe/takes"
        keyfile = f"SN01-{key}.wav"
    else:
        keyfile = key + ".wav"
    shutil.copyfile(source / keyfile, dest)
    return lips.generate(key, LINES[i][1])[:2]


if __name__ == "__main__":
    with ThreadPoolExecutor(4) as pool:
        tasks = {i: pool.submit(pair, i) for i in LINES}
        errors = [(i, str(t.exception())) for i, t in tasks.items() if t.exception()]
        print("WAV/LIP pairs", len(tasks) - len(errors), errors)
        sys.exit(bool(errors))
