from pathlib import Path
import sys
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/"serana-enhancement/source"))
OUT=ROOT/"build"
ST=Path("D:/-dev-/VoiceStudio")
groups={}
rows={}
magic = __name__=="__main__" and "--magic" in sys.argv
if magic:
    OUT=OUT/"Batch04"
for line in (ROOT/("source/magic.txt" if magic else "source/lines.txt")).read_text("utf-8-sig").splitlines():
    if line.startswith("# "):
        group=line[2:]
        groups[group]=[]
    elif line:
        style,cn,en=line.split("|")
        key=f"CS{len(rows)+(273 if magic else 1):03}"
        rows[key]=(cn,en,style)
        groups[group].append(key)

if __name__=="__main__":
    import torch, soundfile as sf, os
    import voice_chapter1 as v
    os.environ["HF_HUB_OFFLINE"]="1"
    os.environ["PATH"]=str(ST/"environment/sox/sox-14.4.2")+os.pathsep+os.environ["PATH"]
    from qwen_tts import Qwen3TTSModel
    for part in ("raw","takes"):
        (OUT/part).mkdir(parents=True,exist_ok=True)
    v.PROFILES["E2"]=(1/(1.05*1.04*1.03),185,874)
    model=Qwen3TTSModel.from_pretrained(str(ST/"models/Qwen3-TTS-12Hz-1.7B-Base"),device_map="cuda:0",dtype=torch.bfloat16,attn_implementation="sdpa")
    for role in ("E2","R3"):
        if role=="E2":
            ref=ST/"references/BingShuang-E2/E2.wav"
            words=ref.with_suffix(".txt").read_text("utf-8-sig").strip()
        else:
            name,words=(ST/"references/Serana-R3-Rain-v4/R3-reference.txt").read_text("utf-8-sig").strip().splitlines()
            ref=ST/name
        prompt=model.create_voice_clone_prompt(ref_audio=str(ref),ref_text=words)
        keys=sorted([k for k,r in rows.items() if (r[2]=="E2")==(role=="E2") and not (OUT/"takes"/f"SN01-{k}.wav").exists()],key=lambda k:len(rows[k][1]))
        for i in range(0,len(keys),8):
            batch=keys[i:i+8]
            torch.manual_seed(v.PROFILES[rows[batch[0]][2]][2])
            wavs,sr=model.generate_voice_clone(text=[rows[k][1] for k in batch],language="English",voice_clone_prompt=prompt,max_new_tokens=320)
            for k,w in zip(batch,wavs,strict=True):
                sf.write(OUT/"raw"/f"SN01-{k}.wav",w,sr,subtype="PCM_24")
                v.finish(ST,OUT,k,rows[k])
                if k=="CS038":
                    path=OUT/"takes"/f"SN01-{k}.wav"
                    audio,rate=sf.read(path)
                    if len(audio)/rate>5.5 and max(abs(audio[-8400:]))<.0013:
                        sf.write(path,audio[:-8400],rate,subtype="PCM_16")
            print(role,i+len(batch),len(keys),flush=True)
