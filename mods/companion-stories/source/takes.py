from pathlib import Path
import sys
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/"serana-enhancement/source"))
OUT=ROOT/"build"
ST=Path("D:/-dev-/VoiceStudio")
groups={}
rows={}
filename,first="lines.txt",1
if __name__=="__main__":
    if "--magic" in sys.argv:
        OUT,filename,first=OUT/"Batch04","magic.txt",273
    if "--blade" in sys.argv:
        OUT,filename,first=OUT/"Blade","blade.txt",1105
    if "--horn" in sys.argv:
        OUT,filename,first=OUT/"Horn","horn.txt",742
    if "--ascent" in sys.argv:
        OUT,filename,first=OUT/"Ascent","ascent.txt",389
    if "--rising" in sys.argv:
        OUT,filename,first=OUT/"Rising","rising.txt",120
    if "--claw" in sys.argv:
        OUT,filename,first=OUT/"Claw","claw.txt",1
    if "--word" in sys.argv:
        OUT,filename,first=OUT/"Batch06","word.txt",568
    if "--lessons" in sys.argv:
        OUT,filename,first=OUT/"Batch05","lessons.txt",347
scripts=[ROOT/"source"/filename]
if filename=="blade.txt":
    scripts.extend(ROOT.parent/m/"story/Blade.txt" for m in ("ice","serana-enhancement"))
if filename=="horn.txt":
    scripts.extend(ROOT.parent/m/"story/Horn.txt" for m in ("ice","serana-enhancement"))
if filename=="ascent.txt":
    scripts.extend(ROOT.parent/m/"story/Ascent.txt" for m in ("ice","serana-enhancement"))
if filename=="rising.txt":
    scripts.extend(ROOT.parent/m/"story/Rising.txt" for m in ("ice","serana-enhancement"))
if filename=="claw.txt":
    scripts.extend(ROOT.parent/m/"story/Claw.txt" for m in ("ice","serana-enhancement"))
for line in "\n".join(p.read_text("utf-8-sig") for p in scripts).splitlines():
    if line.startswith("# "):
        group=line[2:]
        groups[group]=[]
    elif line:
        style,cn,en=line.split("|")
        key=f"CS{len(rows)+first:03}"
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
        offload="--cpu-decoder" in sys.argv
        if offload:
            torch.set_num_threads(6)
            codec=model.model.speech_tokenizer
            device,dtype=codec.device,codec.model.dtype
            codec.device=torch.device("cpu")
            codec.model.to(device=codec.device,dtype=torch.float32)
        size=5 if offload else 8
        for i in range(0,len(keys),size):
            batch=keys[i:i+size]
            if offload:
                torch.cuda.empty_cache()
            torch.manual_seed(v.PROFILES[rows[batch[0]][2]][2])
            wavs,sr=model.generate_voice_clone(text=[rows[k][1] for k in batch],language="English",voice_clone_prompt=prompt,max_new_tokens=320)
            for k,w in zip(batch,wavs,strict=True):
                sf.write(OUT/"raw"/f"SN01-{k}.wav",w,sr,subtype="PCM_24")
                v.finish(ST,OUT,k,rows[k])
                if (k,filename) in {("CS038","lines.txt"),("CS534","ascent.txt")}:
                    path=OUT/"takes"/f"SN01-{k}.wav"
                    audio,rate=sf.read(path)
                    if len(audio)/rate>5.5 and max(abs(audio[-8400:]))<.0013:
                        sf.write(path,audio[:-8400],rate,subtype="PCM_16")
            print(role,i+len(batch),len(keys),flush=True)
        if offload and role=="E2":
            codec.device=device
            codec.model.to(device=device,dtype=dtype)
