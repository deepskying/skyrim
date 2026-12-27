import array
import wave
from concurrent.futures import ThreadPoolExecutor

# isort: off
from record import read, voice
from speech import pair  # isort: skip


# isort: on


def check(entry):
    key, row = entry
    path = voice.take(row)
    if not path.exists():
        return 0
    try:
        with wave.open(str(path)) as f:
            length = f.getnframes() / f.getframerate()
            peak = max(map(abs, array.array("h", f.readframes(f.getnframes()))))
        ratio = len(row[2]) / length
        if peak < 850 or ratio > 23 or ratio < 6 or length > 18:
            print(key, round(length, 2), round(ratio, 1), peak)
        pair(row)
        return 1
    except (OSError, ValueError, AssertionError, wave.Error) as exc:
        print(key, exc)
        return 0


if __name__ == "__main__":
    unique = {voice.ident(row): (k, row) for k, row in read().items()}
    with ThreadPoolExecutor(4) as pool:
        print("validated", sum(pool.map(check, unique.values())), len(unique))
