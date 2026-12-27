"""Local SN01 English dialogue takes. Run with the VoiceStudio venv on Windows."""

import argparse
import csv
import json
import os
from pathlib import Path
import re
import subprocess
import time

STORY = Path(__file__).resolve().parents[1] / "story"
PILOT = ("A13", "A08", "D35", "D52")
# Base speed, target median Hz, seed, following Serana-Voice.md.
PROFILES = {
    "dry": (0.82, 183, 37),
    "plain": (0.88, 182, 42),
    "memory": (0.82, 184, 42),
    "soft": (0.84, 181, 42),
}


def delivery(key):
    if (
        key
        in "A13 A15 A17 A27 B11 B12 B14 B16 B20 B66 B67 B78 B85 B89 C02 C04 C06 C59 D03 D37 D39 D60 D66 D69 E03 E09 E16 F01 F03 F04 F16 F59 G09 G10 G11 G13 G15 G23 G24 G64 G73 G74 H04 H10 H11 H12 H13 H16 H23 H35 I17 I19 I21 I26 I27 I32 I36 I41 I42 I48 J14 J16 J20 J29 J43 J46 J53 J64 J72 K18 K23 K28 K47 K50 L08 L14 L17 L21 L23 L28 L39 L41 M10 M52 M64 M68 M72".split()
    ):
        return "dry"
    if (
        key
        in "D05 D06 D07 D33 D35 D42 D43 E17 E18 E19 E21 E22 E25 F48 F49 F74 H43 I28 I30 I50 I51 I53 I59 I60 I62 I63 J02 J12 J56 J57 K05 K06 K45 K53".split()
        or "A42" <= key <= "A49"
    ):
        return "memory"
    if key in "A29 A31 A33 A36 A51 B28 B45 B47 B69 B70 B76 D40 E01 E29 E30 E31 E32 E33 E34 E35 E42 E43 H18 H28 H49 H56 I08 I09 I65 I66 I68 L35 M35 M37 M39 M47 M62".split() or any(
        a <= key <= b
        for a, b in [
            ("B39", "B44"),
            ("C13", "C25"),
            ("C49", "C60"),
            ("D49", "D74"),
            ("F21", "F35"),
            ("F55", "F71"),
            ("G29", "G45"),
            ("G64", "G71"),
        ]
    ):
        return "soft"
    return "plain"


def later():
    for line in (STORY / "归途与重逢.tsv").read_text("utf-8-sig").splitlines():
        slot, player, zh, en, style, *links = line.split("\t")
        assert style in PROFILES and en and player and zh
        yield int(slot), player, (zh, en, style), " ".join(links).split()


def script():
    rows = {}
    for path in sorted(STORY.glob("01?-*.md")):
        for line in path.read_text("utf-8-sig").splitlines():
            if not re.match(r"^\| [A-Z]\d\d \| 瑟 \|", line):
                continue
            key, _, zh, en = line[2:-2].split(" | ")
            if "B83" <= key <= "B92" or "G75" <= key <= "G82":
                continue
            if (
                key in rows
                or not re.search("[A-Za-z]", en)
                or re.search(r"[\[\]{}<>一-鿿]", en)
            ):
                raise ValueError(line)
            rows[key] = (zh, en, delivery(key))
    if len(rows) != 555:
        raise ValueError(f"Expected 555 lines, got {len(rows)}")
    rows.update({f"R{i}": take for i, _, take, _ in later()})
    return rows


def finish(studio, out, key, row):
    """Create a listening copy without altering the original take."""
    import numpy as np
    import soundfile as sf
    from scipy.signal import find_peaks

    src = out / "raw" / f"SN01-{key}.wav"
    dest = out / "takes" / src.name
    if dest.exists():
        return
    x, sr = sf.read(src)
    if sr != 24000 or x.ndim != 1 or not np.isfinite(x).all() or not len(x):
        raise ValueError(src)
    speed, target, _ = PROFILES[row[2]]
    pitches = []
    for i in range(0, len(x) - 1200, 480):
        frame = x[i : i + 1200]
        if np.mean(frame**2) < 0.0003:
            continue
        frame = (frame - frame.mean()) * np.hanning(len(frame))
        ac = np.correlate(frame, frame, "full")[len(frame) - 1 :]
        peaks, _ = find_peaks(ac, height=ac[0] * 0.42)
        good = peaks[(peaks >= 75) & (peaks <= 220)]
        if len(good):
            pitches.append(sr / good[np.argmax(ac[good])])
    cents = (
        np.clip(1200 * np.log2(target / np.median(pitches)), -90, 90) if pitches else 0
    )
    tmp = dest.with_suffix(".tmp.wav")
    sox = studio / "environment/sox/sox-14.4.2/sox.exe"
    subprocess.run(
        [
            str(sox),
            "-G",
            str(src),
            "-b",
            "16",
            str(tmp),
            "pitch",
            f"{cents:.1f}",
            "tempo",
            "-s",
            f"{speed*1.05*1.04*1.03:.5f}",
            "equalizer",
            "3100",
            "1q",
            "0.85",
        ],
        check=True,
    )
    y, rate = sf.read(tmp)
    if not len(y) or rate != sr:
        raise ValueError(tmp)
    duration = len(y) / rate
    words = len(row[1].split())
    review = (
        duration < max(0.35, words * 0.13)
        or duration > words * 0.72 + 1.7
        or np.max(np.abs(y)) < 0.025
        or np.mean(np.abs(y) > 0.999) > 0.001
    )
    tmp.replace(dest)
    with (out / "quality.csv").open("a", encoding="utf-8", newline="") as f:
        csv.writer(f).writerow(
            [
                key,
                round(duration, 3),
                round(float(cents), 1),
                "review" if review else "unchecked",
            ]
        )


def status(out, rows, state):
    count = sum((out / "takes" / f"SN01-{k}.wav").is_file() for k in rows)
    value = dict(
        state=state,
        pid=os.getpid(),
        completed=count,
        total=len(rows),
        updated=time.strftime("%Y-%m-%d %H:%M:%S"),
    )
    tmp = out / "progress.tmp"
    tmp.write_text(json.dumps(value, indent=2), encoding="utf-8")
    tmp.replace(out / "progress.json")
    print(state, count, "/", len(rows), flush=True)


def generate(studio, out, rows, pending, size):
    os.environ.update(
        HF_HUB_OFFLINE="1",
        HF_HOME=str(studio / "cache/hf"),
        GRADIO_ANALYTICS_ENABLED="False",
    )
    os.environ["PATH"] = (
        str(studio / "environment/sox/sox-14.4.2") + os.pathsep + os.environ["PATH"]
    )
    import torch
    import soundfile as sf
    from qwen_tts import Qwen3TTSModel

    ref = studio / "references/Serana-R3-Rain-v4/R3-reference.txt"
    name, text = ref.read_text("utf-8-sig").strip().splitlines()
    print(torch.cuda.get_device_name(0), name, flush=True)
    model = Qwen3TTSModel.from_pretrained(
        str(studio / "models/Qwen3-TTS-12Hz-1.7B-Base"),
        device_map="cuda:0",
        dtype=torch.bfloat16,
        attn_implementation="sdpa",
    )
    prompt = model.create_voice_clone_prompt(
        ref_audio=str(studio / name), ref_text=text
    )
    for style, (_, _, seed) in PROFILES.items():
        group = sorted(
            (k for k in pending if rows[k][2] == style), key=lambda k: len(rows[k][1])
        )
        for i in range(0, len(group), size):
            if (out / "PAUSE").exists():
                print("Paused before next group")
                return
            keys = group[i : i + size]
            texts = [
                rows[k][1].replace("…", "...").replace("“", '"').replace("”", '"')
                for k in keys
            ]
            torch.manual_seed(seed)
            limit = min(768, max(96, 12 * max(len(t.split()) for t in texts) + 36))
            start = time.monotonic()
            audio, sr = model.generate_voice_clone(
                text=texts,
                language="English",
                voice_clone_prompt=prompt,
                max_new_tokens=limit,
            )
            if sr != 24000 or len(audio) != len(keys):
                raise ValueError((sr, len(audio)))
            for k, wave in zip(keys, audio):
                path = out / "raw" / f"SN01-{k}.wav"
                temp = path.with_suffix(".tmp.wav")
                sf.write(temp, wave, sr, subtype="PCM_24")
                temp.replace(path)
                finish(studio, out, k, rows[k])
                print(k, style, round(len(wave) / sr, 2), flush=True)
            status(out, rows, "running")
            print("group seconds", round(time.monotonic() - start, 1), flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--studio", type=Path, default=Path("D:/-dev-/VoiceStudio"))
    parser.add_argument("--pilot", action="store_true")
    parser.add_argument("--batch", type=int, default=4, choices=range(1, 9))
    parser.add_argument("--later", action="store_true")
    args = parser.parse_args()
    if args.pilot and args.later:
        parser.error("The pilot only contains chapter one lines")
    rows = script()
    rows = {k: v for k, v in rows.items() if k.startswith("R") == args.later}
    out = (
        args.studio
        / "output/local/SeranaNocturne"
        / ("SN23-R3-v1" if args.later else "SN01-R3-v4")
    )
    (out / "raw").mkdir(parents=True, exist_ok=True)
    (out / "takes").mkdir(exist_ok=True)
    import msvcrt

    with (out / "batch.lock").open("a+b") as lock:
        lock.seek(0)
        msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        sheet = out / "script.csv"
        if sheet.exists():
            with sheet.open(encoding="utf-8-sig") as f:
                for row in csv.DictReader(f):
                    if list(rows[row["id"][5:]][1:]) != [
                        row["english"],
                        row["delivery"],
                    ]:
                        raise ValueError("Script changed, use a new output directory")
        with sheet.open("w", encoding="utf-8-sig", newline="") as f:
            writer = csv.writer(f)
            writer.writerow(["id", "chinese", "english", "delivery"])
            for k, fields in rows.items():
                writer.writerow(["SN01-" + k, *fields])
        keys = PILOT if args.pilot else rows
        pending = [k for k in keys if not (out / "raw" / f"SN01-{k}.wav").exists()]
        print(out, len(pending), "pending", flush=True)
        try:
            status(out, rows, "starting")
            for k in keys:
                if k not in pending:
                    finish(args.studio, out, k, rows[k])
            if pending:
                generate(args.studio, out, rows, pending, args.batch)
            state = "pilot" if args.pilot else "complete"
            status(out, rows, "paused" if (out / "PAUSE").exists() else state)
        except BaseException:
            status(out, rows, "failed")
            raise


if __name__ == "__main__":
    main()
