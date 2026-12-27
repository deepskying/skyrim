"""Local Skyrim US English LIP generation, keyed by the final WAV and transcript."""

import csv
import hashlib
import os
import struct
import subprocess
import tempfile
import wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from voice_chapter1 import script

BUILD = Path(__file__).resolve().parents[1] / "build"
TOOLS = BUILD / "liptool"
EXE = Path(os.getenv("SN_FACEFX", TOOLS / "Tools/Audio/FaceFXWrapper.exe")).resolve()
CDF = Path(os.getenv("SN_FONIX", TOOLS / "FonixData.cdf")).resolve()
TAKES = Path(
    os.getenv(
        "SN_TAKES", "D:/-dev-/VoiceStudio/output/local/SeranaNocturne/SN01-R3-v4/takes"
    )
)
SOX = Path(
    os.getenv("SN_SOX", "D:/-dev-/VoiceStudio/environment/sox/sox-14.4.2/sox.exe")
)
CACHE = BUILD / "lips"


def converted(key):
    folder = (
        Path(os.getenv("SN23_TAKES", TAKES.parents[1] / "SN23-R3-v1/takes"))
        if key.startswith("R")
        else TAKES
    )
    original = folder / f"SN01-{key}.wav"
    with wave.open(str(original)) as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (
            1,
            2,
            24000,
        ) and w.getnframes() > 0
    cache = BUILD / "voice44100"
    cache.mkdir(exist_ok=True, parents=True)
    dest = cache / (hashlib.sha256(original.read_bytes()).hexdigest() + ".wav")
    if not dest.exists():
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            output = Path(tmp) / "converted.wav"
            subprocess.run(
                [
                    str(SOX),
                    "-R",
                    str(original),
                    "-b",
                    "16",
                    str(output),
                    "rate",
                    "-v",
                    "44100",
                ],
                check=True,
            )
            output.replace(dest)
    return dest


def duration(path):
    with wave.open(str(path)) as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, 44100)
        return w.getnframes() / 44100


def validate(blob, seconds):
    # The size includes 16 bytes outside the zero-run encoded stream.
    if len(blob) < 20:
        raise ValueError("Truncated LIP")
    version, size, flags = struct.unpack_from("<III", blob)
    if version != 1 or flags != 13 or not 28 < size < 2000000:
        raise ValueError("Unexpected Skyrim LIP header")
    decoded = bytearray()
    pos = 12
    while pos < len(blob):
        if blob[pos]:
            decoded.append(blob[pos])
            pos += 1
        else:
            length = struct.unpack_from("<H", blob, pos + 1)[0]
            if not length or len(decoded) + length > size:
                raise ValueError("Bad LIP run")
            decoded.extend(bytes(length))
            pos += 3
    frames, start, channels = struct.unpack_from("<IiI", decoded)
    if len(decoded) != size - 16 or size != 28 + 132 * frames or channels != 16:
        raise ValueError(f"Invalid LIP data {size=} {frames=} {channels=}")
    # Expression tracks can continue beyond the last phoneme. Compare only
    # the mouth channels, accounting for the signed lead-in.
    active = []
    for i, values in enumerate(struct.iter_unpack("<33f", memoryview(decoded)[12:])):
        if not all(-2 <= v <= 2 for v in values):
            raise ValueError("Invalid facial weight")
        if max(values[:channels]) > 0.02:
            active.append(i + start)
    if not active or active[-1] < 0 or active[0] / 30 >= seconds:
        raise ValueError("No visible mouth activity during WAV")
    end = (active[-1] + 1) / 30
    if abs(end - seconds) > 0.5:
        raise ValueError(f"Mouth ends at {end:.3f}s for WAV {seconds:.3f}s")
    return frames, end


def transcript(text):
    return (
        text.replace("’", "'")
        .replace("…", "...")
        .replace("“", "")
        .replace("”", "")
        .strip()
    )


def generate(key, text):
    wav = converted(key)
    seconds = duration(wav)
    words = transcript(text)
    digest = hashlib.sha256(
        b"Skyrim/USEnglish/0.41\0" + wav.read_bytes() + b"\0" + words.encode("ascii")
    ).hexdigest()
    lip = CACHE / (digest + ".lip")
    if not lip.exists():
        CACHE.mkdir(exist_ok=True, parents=True)
        if not EXE.is_file() or not CDF.is_file():
            raise FileNotFoundError(
                "Set SN_FACEFX and SN_FONIX for local LIP generation"
            )
        with tempfile.TemporaryDirectory(dir=CACHE) as workspace:
            tmp = Path(workspace)
            result = subprocess.run(
                [
                    EXE,
                    "Skyrim",
                    "USEnglish",
                    CDF,
                    wav,
                    "speech16.wav",
                    "speech.lip",
                    words,
                ],
                cwd=tmp,
                capture_output=True,
                timeout=60,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
            )
            output = tmp / "speech.lip"
            if result.returncode or not output.is_file():
                raise RuntimeError(
                    f"{key}: FaceFX {result.returncode} {result.stdout[-300:]} {result.stderr[-300:]}"
                )
            validate(output.read_bytes(), seconds)
            output.replace(lip)
    frames, end = validate(lip.read_bytes(), seconds)
    return wav, lip, seconds, frames, end


def batch():
    def run(pair):
        key, (_, text, _) = pair
        try:
            wav, lip, seconds, frames, end = generate(key, text)
            return (
                key,
                wav.name,
                lip.name,
                round(seconds, 4),
                frames,
                round(end - seconds, 4),
            )
        except Exception as e:
            print(key, e, flush=True)
            return key, "", "", "", "", ""

    rows = script()
    with ThreadPoolExecutor(max_workers=4) as pool:
        report = list(pool.map(run, rows.items()))
    missing = [r[0] for r in report if not r[2]]
    if missing:
        raise RuntimeError(f"{len(missing)} failed: {missing[:12]}")
    with (CACHE / "SN01.csv").open("w", newline="", encoding="utf-8-sig") as f:
        writer = csv.writer(f)
        writer.writerow(["line", "wav", "lip", "seconds", "frames", "delta"])
        writer.writerows(report)
    print(
        len(report),
        "verified, duration offsets",
        min(r[-1] for r in report),
        max(r[-1] for r in report),
    )


if __name__ == "__main__":
    batch()
