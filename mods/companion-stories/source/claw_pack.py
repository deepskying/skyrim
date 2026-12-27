"""Additive 0.9.0 chapter. The order of lines is also the cosave and ESP numbering."""
import io
import subprocess
import sys
import wave
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pack import ROOT, OUT, BASE, QUEST, forms as legacy_forms, records, make, lips, p
from build import fields
from claw_performance import performance
from verify import MO, mods

VERSION="0.9.0"
folder=OUT/"Claw"
parts=[
    ("CompanionStoriesClaw","CCG","BingShuang.esp",3,ROOT/"source/claw.txt",mods["CompanionStories"]),
    ("BingShuangClaw","CCI","BingShuang.esp",1,ROOT.parent/"ice/story/Claw.txt",mods["BingShuangReturn"]),
    ("SeranaNocturneClaw","CCS","SeranaNocturne.esp",2,ROOT.parent/"serana-enhancement/story/Claw.txt","随从增强-瑟拉娜-SeranaNocturne"),
]
added={}
def forms(n):
    if n in added: return added[n]
    if n<256:
        return legacy_forms(n)
    assert n<=510
    return tuple(BASE+x+n-256 for x in (0xd00,0xe00,0xf00,0x801))

rows,groups,choices,owners,beats={},{},{},{},{}
def read(path,team):
    for line in path.read_text("utf-8-sig").splitlines():
        if line.startswith("# "):
            scene,_,prompt=line[2:].partition("|")
            assert scene not in groups and scene.isidentifier()
            beat=scene if team==3 else scene[1:]
            if beat not in beats:
                beats[beat]=len(beats)
            owners[scene]=(team,beat)
            groups[scene]=[]
            if prompt:
                choices[scene]=prompt
        elif line:
            key=f"CS{len(rows)+1:03}"
            style,cn,en=line.split("|")
            assert cn and en.isascii() and (team==3 or (style=="E2")==(team==1))
            rows[key]=(cn,en,style)
            groups[scene].append(key)
for _,_,_,team,path,_ in parts:
    read(path,team)
assert len(rows)==119 and groups["IJob"]==["CS078"] and groups["SJob"]==["CS099"]

for _,_,_,team,path,_ in parts:
    read(path.with_name("rising.txt" if team==3 else "Rising.txt"),team)
assert len(rows)==388 and beats["Notes"]==28

for _,_,_,team,path,_ in parts:
    read(path.with_name("ascent.txt" if team==3 else "Ascent.txt"),team)
assert len(rows)==741 and beats["Grumble"]==106
assert groups["Grumble"][0]=="CS389" and groups["IRoad"]==["CS640"] and groups["SRoad"]==["CS691"]

# Each light plugin has its own local namespace. Reserve the old ranges,
# including unused branches, so later chapters cannot alias an old topic.
for _,_,_,team,_,_ in parts:
    used={QUEST}
    new=[]
    for scene,keys in groups.items():
        if owners[scene][0]!=team: continue
        for key in keys:
            n=int(key[2:])
            if n<=388: used.update(forms(n))
            else: new.append(n)
    free=iter(sorted(set(range(QUEST+1,BASE+0x1000))-used))
    for n in new:
        added[n]=tuple(next(free) for _ in range(4))

# Freeze the first three chapters. New IDs use only slots absent from the
# emitted records. Each chapter is appended as a complete, ordered unit.
for _,_,_,team,path,_ in parts:
    read(path.with_name("horn.txt" if team==3 else "Horn.txt"),team)
assert len(rows)==1104 and beats["BarrowAgain"]==184
assert groups["IBarrowAgain"]==["CS991"] and groups["SBarrowAgain"]==["CS1048"]
for _,_,_,team,_,_ in parts:
    used={QUEST}
    pending=[]
    for scene,keys in groups.items():
        if owners[scene][0]!=team: continue
        for k in keys:
            n=int(k[2:])
            size=4 if scene in choices and k==keys[0] else 2
            if n<=741:
                used.update(forms(n)[:size])
            else:
                pending.append((n,size))
    free=sorted(set(range(QUEST+1,BASE+0x1000))-used)
    need=sum(size for _,size in pending)
    if need>len(free):
        raise ValueError(f"team {team} needs {need} slots, only {len(free)} available")
    for n,size in pending:
        added[n]=tuple(free[:size])+(BASE,)*(4-size)
        del free[:size]

# Team 3 spills into a second light plugin. Solo topics stay with their actors.
for _,_,_,team,path,_ in parts:
    read(path.with_name("blade.txt" if team==3 else "Blade.txt"),team)
assert len(rows)==1864 and beats["Cellar"]==261
blade="CompanionStoriesBlade"
outputs=parts+[(blade,"CCB",parts[0][2],3,ROOT/"source/blade.txt",parts[0][-1])]
def belongs(scene,name,team):
    return owners[scene][0]==team and (name==blade)==(team==3 and int(groups[scene][0][2:])>1104)

for team in (1,2,3):
    used={QUEST,BASE+0xffe}
    pending=[]
    for scene,keys in groups.items():
        if owners[scene][0]!=team: continue
        for k in keys:
            n=int(k[2:])
            size=4 if scene in choices and k==keys[0] else 2
            if n>1104: pending.append((n,size))
            elif team!=3: used.update(forms(n)[:size])
    free=iter(sorted(set(range(QUEST+1,BASE+0xfff))-used))
    for n,size in pending:
        added[n]=tuple(next(free) for _ in range(size))+(BASE,)*(4-size)
acting,reactions=performance(groups,owners)

def header():
    folder.mkdir(exist_ok=True)
    lines=["enum class Beat { "+", ".join(beats)+", Count };",
           "struct Block { Beat beat; int team, first, last; bool prompt; };",
           "constexpr Block blocks[]={"]
    for k,keys in groups.items():
        team,beat=owners[k]
        lines.append(f"    {{Beat::{beat},{team},{int(keys[0][2:])},{int(keys[-1][2:])},{int(k in choices)}}},")
    lines+=["};","constexpr int speaker[]={0,"+",".join("1" if v[2]=="E2" else "2" for v in rows.values())+"};"]
    lines.append("constexpr int listenerFace[]={0,"+",".join(str(reactions.get(k,0)) for k in rows)+"};")
    for idx,label in enumerate(("dialIDs","infoIDs","gateIDs")):
        lines.append(f"constexpr unsigned {label}[]={{0,"+",".join(hex(forms(n)[idx]-BASE) for n in range(1,len(rows)+1))+"};")
    (OUT/"claw.h").write_text("\n".join(lines)+"\n","utf8")

def compile_bridge():
    base=MO.parent
    ck=base/"TOOLS/+creation kit"
    inc=";".join(map(str,[ROOT/"source",ROOT.parent/"companion-core/scripts",base/"SkyrimSE/Data/Scripts",ck/"Data/Source/Scripts"]))
    subprocess.run([ck/"Papyrus Compiler/PapyrusCompiler.exe","CSClawBridge","-i="+inc,
                    "-o="+str(folder),"-f="+str(ck/"Data/Source/Scripts/TESV_Papyrus_Flags.flg")],check=True)

def audio(second=False,ascent=False,horn=False,blade_part=False):
    root=OUT/"Blade" if blade_part else OUT/"Horn" if horn else OUT/"Ascent" if ascent else OUT/"Rising" if second else folder
    start,end=(1105,len(rows)) if blade_part else (742,1104) if horn else (389,741) if ascent else (120,388) if second else (1,119)
    keys=list(rows)[start-1:end]
    lips.BUILD=root
    lips.CACHE=root/"lips"
    lips.TAKES=root/"takes"
    def generate(k):
        try:
            return lips.generate(k,rows[k][1])
        except Exception as exc:
            raise RuntimeError(k) from exc
    with ThreadPoolExecutor(4) as pool:
        return dict(zip(keys,pool.map(generate,keys),strict=True))

def runtime():
    return {"Scripts/CSClawBridge.pex":(folder/"CSClawBridge.pex").read_bytes(),
            "SKSE/Plugins/CSClaw.dll":(ROOT/"native/build/windows/x64/release/CSClaw.dll").read_bytes()}

def archive(name):
    return folder/f"{name}-{VERSION}.zip"

def build(files):
    compile_bridge()
    for name,tag,master,team,path,mod in outputs:
        selected={k:v for k,v in groups.items() if belongs(k,name,team)}
        assets=make(False,files,chapter=(name,tag,master,VERSION,"奥杜因主线 · 同行故事"),
                    rows=rows,groups=selected,choices=choices,extra={},forms=forms,acting=acting,potion=team==1)
        assets.update(runtime())
        with zipfile.ZipFile(archive(name),"w",zipfile.ZIP_DEFLATED) as z:
            for k,v in assets.items():
                z.writestr(k,v)

def verify(installed=False):
    seen=set()
    for name,tag,master,team,path,mod in outputs:
        with zipfile.ZipFile(archive(name)) as z:
            assert not z.testzip()
            assets={k:z.read(k) for k in z.namelist()}
        assert runtime().items() <= assets.items()
        entries=list(records(assets[name+".esp"]))
        assert entries[0][2]&0x200 and assets[f"SEQ/{name}.seq"]==p(QUEST)
        assert [v[:-1].decode() for k,v in fields(entries[0][3]) if k=="MAST"]==["Skyrim.esm","Dawnguard.esm",master]
        index={fid:(t,list(fields(data))) for t,fid,_,data in entries[1:]}
        count=0
        for scene,keys in groups.items():
            if not belongs(scene,name,team): continue
            for key in keys:
                n=int(key[2:])
                d,i,g,b=forms(n)
                custom=scene in choices and key==keys[0]
                assert index[d][0]=="DIAL" and index[i][0]=="INFO" and key not in seen
                topic,info=dict(index[d][1]),dict(index[i][1])
                assert topic["QNAM"]==p(QUEST) and info["TPIC"]==p(d)
                assert info["NAM1"][:-1].decode()==rows[key][0]
                face,strength=acting.get(key,(0,0))
                assert info["TRDT"]==p(face)+p(strength)+p(0)+p(1)+p(0)+p(int(bool(face)))
                ice=rows[key][2]=="E2"
                conditions=[v[8:16] for k,v in index[i][1] if k=="CTDA"]
                assert conditions==[p(72)+p(0x02000805 if ice else 0x01002b6c)]+([p(74)+p(g)] if custom else [])
                if custom:
                    assert topic["FULL"][:-1].decode()==choices[scene] and topic["BNAM"]==p(b)
                    assert index[g][0]=="GLOB" and index[b][0]=="DLBR" and dict(index[b][1])["SNAM"]==p(d)
                else:
                    assert topic["SNAM"]==b"SCEN"
                voice="BSIceVoice" if ice else "DLC1SeranaVoice"
                stem=f"Sound/Voice/{name}.esp/{voice}/{tag.lower()}_{tag.lower()}n{n:03}_{i-BASE:08x}_1"
                with wave.open(io.BytesIO(assets[stem+".wav"])) as w:
                    assert (w.getframerate(),w.getnchannels(),w.getsampwidth())==(44100,1,2)
                    assert any(w.readframes(w.getnframes()))
                    lips.validate(assets[stem+".lip"],w.getnframes()/44100)
                count+=1
                seen.add(key)
        assert len(assets)==4+count*2
        if installed:
            for k,v in assets.items():
                assert (MO/"mods"/mod/k).read_bytes()==v,k
            for file,prefix in (("plugins","*"),("loadorder","")):
                assert (MO/f"profiles/dev/{file}.txt").read_text("utf-8-sig").splitlines().count(prefix+name+".esp")==1
        print(name,count,"installed" if installed else "verified")
    assert seen==set(rows)

if __name__=="__main__":
    header()
    if "--preview" in sys.argv:
        from preview_magic import preview
        second="--rising" in sys.argv
        ascent="--ascent" in sys.argv
        horn="--horn" in sys.argv
        blade_part="--blade" in sys.argv
        files=audio(second,ascent,horn,blade_part)
        for name,tag,master,team,path,mod in parts:
            subset={k:v for k,v in groups.items() if owners[k][0]==team and v[0] in files}
            preview({k:files[k] for keys in subset.values() for k in keys},tag,OUT/"Blade" if blade_part else OUT/"Horn" if horn else OUT/"Ascent" if ascent else OUT/"Rising" if second else folder,
                    groups=subset,rows=rows,choices=choices)
    elif "--header" not in sys.argv:
        if "--installed" not in sys.argv:
            build(audio() | audio(True) | audio(ascent=True) | audio(horn=True) | audio(blade_part=True))
        verify("--installed" in sys.argv)
