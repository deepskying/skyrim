import importlib
from concurrent.futures import ThreadPoolExecutor

from voice import WORK, ident, read, take

lips = importlib.import_module("lips")
lips.BUILD = WORK
lips.TAKES = WORK / "takes"
lips.CACHE = WORK / "lips"


def pair(row):
    return lips.generate(ident(row), row[2])[:2]


# The FaceFX end check is strict. Remove only a quiet tail on the affected takes.
def trim():
    import array
    import wave

    for key in ("334", "471", "481"):
        path = take(read()[key])
        with wave.open(str(path)) as w:
            x = array.array("h", w.readframes(w.getnframes()))
            param = w.getparams()
        if len(x) / 24000 < (3.84 if key == "334" else 4.95):
            continue
        if max(map(abs, x[-3600:])) > 360:
            continue
        x = x[:-3600]
        for i in range(240):
            x[-1 - i] = int(x[-1 - i] * i / 240)
        with wave.open(str(path), "wb") as w:
            w.setparams(param)
            w.writeframes(x.tobytes())


if __name__ == "__main__":
    trim()
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(pair, (r for r in read().values() if take(r).exists())))
        print(len(results))
