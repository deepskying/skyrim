"""Export the magic conversations as a listening reel and bilingual cue sheet."""
import csv
import sys
import numpy as np
import soundfile as sf
from pack import OUT, groups, rows, magic_audio, choices

rate = 44100


def timestamp(samples):
    ms = round(samples * 1000 / rate)
    return f"00:{ms//60000:02}:{ms//1000%60:02},{ms%1000:03}"


def preview(recordings, name, folder, *, groups=groups, rows=rows, choices=choices):
    stem = "CompanionStories-" + name
    parts, cues = [], []
    pos = 0

    def append(data, text=None):
        nonlocal pos
        if text:
            cues.append(f"{len(cues)+1}\n{timestamp(pos)} --> {timestamp(pos+len(data))}\n{text}\n")
        parts.append(data)
        pos += len(data)

    with (folder / ("lines.csv" if name=="04" else name+".csv")).open("w", encoding="utf-8-sig", newline="") as f:
        table = csv.writer(f)
        table.writerow(["编号", "场景", "角色", "中文", "英文", "起点", "秒", "峰值", "口型结束"])
        for scene, keys in groups.items():
            if keys[0] not in recordings:
                continue
            start = len(parts)
            if scene in choices:
                append(np.zeros(rate*2), "龙裔　" + choices[scene])
            elif not scene.endswith("答") and parts:
                append(np.zeros(rate))
            for key in keys:
                cn, en, style = rows[key]
                role = "冰霜" if style == "E2" else "瑟拉娜"
                wav, _, seconds, _, end = recordings[key]
                x, sr = sf.read(wav)
                peak = np.max(np.abs(x))
                assert sr == rate and x.ndim == 1 and np.isfinite(x).all() and peak > .025, key
                assert np.mean(np.abs(x) >= .999) < .001, key
                table.writerow([key, scene, role, cn, en, timestamp(pos), round(seconds,3),
                                round(peak,4), round(end,3)])
                gain = min(.9 / peak, .075 / np.sqrt(np.mean(x*x)), 3)
                append(x*gain, f"{role}　{cn}\n{en}")
                append(np.zeros(int(rate*.45)))
            if name=="04" and not scene.endswith("答") and scene not in choices:
                sf.write(folder / (scene + ".mp3"), np.concatenate(parts[start:]), rate)
    sf.write(folder / (stem+".mp3"), np.concatenate(parts), rate)
    (folder / (stem+".srt")).write_text("\n".join(cues), "utf-8-sig")
    print(len(recordings), "lines,", timestamp(pos))


if __name__ == "__main__":
    if "--word" in sys.argv:
        preview(magic_audio(6), "06", OUT/"Batch06")
    elif "--lessons" in sys.argv:
        recordings = magic_audio(5)
        for name, start, stop in [("05A","M06","M14"),("05B","M14","M21Ward"),("05C","M21Ward",None)]:
            preview({k:v for k,v in recordings.items() if k>=groups[start][0] and
                     (not stop or k<groups[stop][0])}, name, OUT/"Batch05")
    else:
        preview(magic_audio(), "04", OUT/"Batch04")
