"""Offline English takes. Use VoiceStudio's environment/venv/Scripts/python.exe."""

import hashlib
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
WORK = HERE.parent / "build/home"
ST = Path("D:/-dev-/VoiceStudio")
sys.path.insert(0, str(HERE.parents[1] / "serana-enhancement/source"))


def read():
    rows = {}
    for path in sorted(HERE.glob("*.lines")):
        for line in path.read_text("utf-8-sig").splitlines():
            if not line or line.startswith("#"):
                continue
            key, who, zh, en = line.split("|")
            assert key not in rows and who in ("I", "M", "S") and zh and en, line
            rows[key] = (who, zh, en)
    return rows


def ident(row):
    return "BH" + hashlib.sha256((row[0] + row[2]).encode()).hexdigest()[:14]


def take(row):
    return WORK / "takes" / ("SN01-" + ident(row) + ".wav")


def generate(source=read):
    os.environ["HF_HUB_OFFLINE"] = "1"
    os.environ["PATH"] = (
        str(ST / "environment/sox/sox-14.4.2") + os.pathsep + os.environ["PATH"]
    )
    import gc

    import soundfile as sf
    import torch
    import voice_chapter1 as v
    from qwen_tts import Qwen3TTSModel

    for d in ("raw", "takes"):
        (WORK / d).mkdir(exist_ok=True, parents=True)

    def load(kind):
        return Qwen3TTSModel.from_pretrained(
            str(ST / ("models/Qwen3-TTS-12Hz-1.7B-" + kind)),
            device_map=os.getenv("BSH_DEVICE", "cuda:0"),
            dtype=torch.bfloat16,
            attn_implementation="sdpa",
        )

    mom = WORK / "mother.wav"
    phrase = "Come in, dear. Sit down by the fire. I've heard so much about you, I feel as though we've already met."
    if not mom.exists():
        model = load("VoiceDesign")
        torch.manual_seed(922)
        ws, sr = model.generate_voice_design(
            text=phrase,
            language="English",
            instruct="An elderly woman in her early seventies, a learned and quietly amused retired teacher. Warm low register, a little age and breath in her voice, precise, intimate conversational delivery, subtle northern English accent. Clean studio speech.",
            max_new_tokens=220,
        )
        sf.write(mom, ws[0], sr)
        del model
        gc.collect()
        torch.cuda.empty_cache()
    # A clean, previously approved take gives the model a shorter reference.
    reference = read()["479"]
    if take(reference).exists():
        mom, phrase = take(reference), reference[2]
    ice = ST / "references/BingShuang-E2/E2.wav"
    ref, words = (
        (ST / "references/Serana-R3-Rain-v4/R3-reference.txt")
        .read_text("utf-8-sig")
        .strip()
        .splitlines()
    )
    voices = {
        "I": (ice, ice.with_suffix(".txt").read_text("utf-8-sig").strip()),
        "M": (mom, phrase),
        "S": (ST / ref, words),
    }
    v.PROFILES.update(
        I=(1 / (1.05 * 1.04 * 1.03), 185, 874), M=(0.88, 158, 922), S=v.PROFILES["soft"]
    )
    if any(r[0] == "U" for r in source().values()):
        scholar = WORK / "scholar.wav"
        sample = "You're welcome to read the manuscripts here. Just make sure every page finds its way back to my desk."
        if not scholar.exists():
            model = load("VoiceDesign")
            torch.manual_seed(357)
            ws, sr = model.generate_voice_design(
                text=sample,
                language="English",
                instruct="Very deep mature male fantasy orc librarian with gravelly bass, precise diction, dry wit and stern but patient delivery. Natural English, close studio microphone, calm clear speech.",
                max_new_tokens=170,
            )
            sf.write(scholar, ws[0], sr)
            del model
            gc.collect()
            torch.cuda.empty_cache()
        voices["U"] = (scholar, sample)
        v.PROFILES["U"] = (0.94, 168, 357)
    model = load("Base")
    prompts = {}
    while True:
        rows = source()
        todo = {ident(r): r for r in rows.values() if not take(r).exists()}
        if not todo:
            break
        role = next(iter(todo.values()))[0]
        if role not in prompts:
            path, txt = voices[role]
            prompts[role] = model.create_voice_clone_prompt(
                ref_audio=str(path), ref_text=txt
            )
        batch = sorted(
            (k for k, r in todo.items() if r[0] == role), key=lambda k: len(todo[k][2])
        )[:8]
        torch.manual_seed(v.PROFILES[role][2])
        ws, sr = model.generate_voice_clone(
            text=[todo[k][2] for k in batch],
            language="English",
            voice_clone_prompt=prompts[role],
            max_new_tokens=300,
        )
        for k, w in zip(batch, ws, strict=True):
            _, cn, en = todo[k]
            sf.write(WORK / "raw" / f"SN01-{k}.wav", w, sr, subtype="PCM_24")
            v.finish(ST, WORK, k, (cn, en, role))
        print(role, len(todo) - len(batch), "pending", flush=True)


if __name__ == "__main__":
    generate()
