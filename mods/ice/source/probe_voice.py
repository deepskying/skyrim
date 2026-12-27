"""Regenerate only the divining crystal lines with the existing E2 and R3 profiles."""
import os
from pathlib import Path
from bs_voice import LINES, PROBE, SERANA, WORK
import voice_chapter1 as voice

studio = Path("D:/-dev-/VoiceStudio")
out = WORK / "probe"
os.environ["HF_HUB_OFFLINE"] = "1"
os.environ["PATH"] = str(studio / "environment/sox/sox-14.4.2") + os.pathsep + os.environ["PATH"]


def generate():
    import torch
    import soundfile as sf
    from qwen_tts import Qwen3TTSModel
    for name in ("raw", "takes"):
        (out / name).mkdir(parents=True, exist_ok=True)
    voice.PROFILES["E2"] = (1 / (1.05 * 1.04 * 1.03), 185, 874)
    model = Qwen3TTSModel.from_pretrained(
        str(studio / "models/Qwen3-TTS-12Hz-1.7B-Base"), device_map="cuda:0",
        dtype=torch.bfloat16, attn_implementation="sdpa")
    for serana in (True, False):
        ref = studio / "references/BingShuang-E2/E2.wav"
        if serana:
            name, words = (studio / "references/Serana-R3-Rain-v4/R3-reference.txt").read_text("utf-8-sig").strip().splitlines()
            ref = studio / name
        else:
            words = ref.with_suffix(".txt").read_text("utf-8-sig").strip()
        prompt = model.create_voice_clone_prompt(ref_audio=str(ref), ref_text=words)
        style = "plain" if serana else "E2"
        todo = sorted([i for i in PROBE if (i in SERANA) == serana and
                       not (out / f"takes/SN01-BS00-{i:03}.wav").exists()],
                      key=lambda i: (len(LINES[i][1]), i))
        for start in range(0, len(todo), 6):
            batch = todo[start:start+6]
            torch.manual_seed(voice.PROFILES[style][2])
            audio, rate = model.generate_voice_clone(text=[LINES[i][1] for i in batch],
                language="English", voice_clone_prompt=prompt, max_new_tokens=320)
            for i, samples in zip(batch, audio, strict=True):
                key = f"BS00-{i:03}"
                sf.write(out / "raw" / f"SN01-{key}.wav", samples, rate, subtype="PCM_24")
                voice.finish(studio, out, key, (*LINES[i], style))
                print(key, style, round(len(samples)/rate, 2), flush=True)


if __name__ == "__main__":
    generate()
