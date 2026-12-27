"""Build two ESL-flagged scene plugins and the native dialogue index."""
from takes import OUT, ROOT, rows, groups
import sys, struct as st, zipfile
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0,str(ROOT.parent/"ice/source"))
from build import sub, z, p, record, records, group
import lips, csv

VERSION="0.4.1"

# Retain all original record IDs. Match the new subtitles to the recorded takes.
extra={}
for batch,first,last in [(2,108,185),(3,186,272)]:
    name=f"{batch:02}"
    folder=OUT/f"Batch{name}"
    with zipfile.ZipFile(folder/f"CompanionStories-{name}.zip") as audio:
        manifest=list(csv.reader(audio.read("lines.csv").decode("utf-8-sig").splitlines()))[1:]
        assert len(manifest)==last-first+1 and len(rows)==first-1
        for line in (ROOT/f"source/lines-{name}.txt").read_text("utf-8-sig").splitlines():
            if line.startswith("# "):
                scene="续"+line.split(" · ",1)[1]
                assert scene not in groups
                groups[scene]=[]
            elif line:
                style,cn,en=line.split("|")
                n=len(rows)+1
                key=f"CS{n:03}"
                entry=manifest[n-first]
                assert entry[0]==key and entry[1].endswith(" · "+scene[1:])
                assert entry[2:5]==["冰霜" if style=="E2" else "瑟拉娜",cn,en]
                rows[key]=(cn,en,style)
                groups[scene].append(key)
                extra[key]={ext:audio.read(f"Voice/{key}.{ext}") for ext in ("wav","lip")}
        assert len(rows)==last

lips.BUILD=OUT
lips.CACHE=OUT/"lips"
lips.TAKES=OUT/"takes"
BASE=0x03000000
QUEST=BASE+0x800
titles={
    "归途":"刚才在大厅里，你怎么了？",
    "共情":"我也想替她说两句。",
    "辩解":"也许他有急着要卷轴的理由。",
    "担心":"你在担心她？",
    "手伤":"要是你母亲见你这样回家呢？",
    "重逢":"你还想见她吗？",
    "左边":"我看见你往前走了半步。",
    "自省":"你还在想你们初见的时候？",
    "赠礼":"我接受了赠礼。你怎么一直看着我？",
    "暂停":"我想先赶路，晚点再聊。",
    "回家":"先回去看你母亲吧。",
}
choices={}
scripts = [(ROOT/f"source/{name}.txt").read_text("utf-8-sig") for name in ("magic", "lessons", "word")]
for line in "\n".join(scripts).splitlines():
    if line.startswith("# "):
        scene,_,prompt=line[2:].partition("|")
        assert scene not in groups
        groups[scene]=[]
        if prompt:
            choices[scene]=prompt
    elif line:
        style,cn,en=line.split("|")
        assert style in ("E2","plain","dry","soft") and cn and en
        key=f"CS{len(rows)+1:03}"
        groups[scene].append(key)
        rows[key]=(cn,en,style)
assert all(len(groups[k])==1 for k in choices) and groups["M06"][0]=="CS347" and groups["M28"][0]=="CS568" and len(rows)==592

def forms(n):
    # Preserve CS001–511. Reuse free slots below the first shared topic for later DIALs.
    assert 1 <= n <= 592
    if n >= 512:
        return tuple(BASE+x+n-512 for x in (0x810,0xf00,0xd00,0xe00))
    return tuple(BASE+x+n for x in ((0x900,0xa00,0xb00,0xc00) if n<256 else (0xb00,0xa00,0xc00,0xd00)))

def magic_audio(batch=4):
    folder=OUT/f"Batch{batch:02}"
    lips.BUILD=folder
    lips.CACHE=folder/"lips"
    lips.TAKES=folder/"takes"
    first,last={4:(273,346),5:(347,567),6:(568,592)}[batch]
    keys=[k for k in rows if first<=int(k[2:])<=last]
    with ThreadPoolExecutor(4) as pool:
        return dict(zip(keys,pool.map(lambda k:lips.generate(k,rows[k][1]),keys),strict=True))

def cond(fn,arg):
    return sub("CTDA",st.pack("<IfIIIIII",0,1.,fn,arg,0,0,0,0xffffffff))

def make(main,files,*,chapter=None,groups=groups,rows=rows,choices=choices,extra=extra,forms=forms,acting=None,potion=False):
    if chapter:
        name,tag,master,version,caption=chapter
    else:
        name,tag=("BingShuangReturn","BSR") if main else ("CompanionStories","CS1")
        master,version,caption="BingShuang.esp",VERSION,"下山的人 · "+("归途" if main else "同行")
    chunks={k:[] for k in ["GLOB","DIAL","QUST","DLBR"]}
    chunks["QUST"].append(record("QUST",QUEST,0,sub("EDID",z(tag))+sub("FULL",z(caption))+sub("DNAM",st.pack("<HBBII",0x8011,50,0,0,0))+sub("NEXT",b"")+sub("ANAM",p(0))))
    assets={}
    for idx,(scene,keys) in enumerate(groups.items()):
        if (scene in titles)!=main: continue
        runs=[keys] if scene in titles else [[k] for k in keys]
        for run in runs:
            n=int(run[0][2:])
            ser=rows[run[0]][2]!="E2"
            d,i,g,b=forms(n)
            ed=f"{tag}N{n:03}"
            dial=sub("EDID",z(ed))
            custom=main or (scene in choices and run[0]==keys[0])
            if custom:
                chunks["GLOB"].append(record("GLOB",g,0,sub("EDID",z(ed+"Gate"))+sub("FNAM",b"f")+sub("FLTV",p(0))))
                chunks["DLBR"].append(record("DLBR",b,0,sub("EDID",z(ed+"Branch"))+sub("QNAM",p(QUEST))+sub("TNAM",p(0))+sub("DNAM",p(1))+sub("SNAM",p(d))))
                dial+=sub("FULL",z((titles if main else choices)[scene]))
            dial+=sub("PNAM",st.pack("<f",70.))
            if custom: dial+=sub("BNAM",p(b))
            dial+=sub("QNAM",p(QUEST))+sub("DATA",p(0) if custom else bytes.fromhex("00020e00"))+sub("SNAM",b"CUST" if custom else b"SCEN")+sub("TIFC",p(1))
            info=sub("ENAM",p(0x200))+sub("TPIC",p(d))+sub("PNAM",p(0))+sub("CNAM",b"\0")
            for pos,key in enumerate(run,1):
                expression=(acting or {}).get(key,(0,0))
                info+=sub("TRDT",st.pack("<IIIB3xIB3x",*expression,0,pos,0,int(bool(expression[0]))))+sub("NAM1",z(rows[key][0]))+sub("NAM2",b"\0")+sub("NAM3",b"\0")
                voice="DLC1SeranaVoice" if ser else "BSIceVoice"
                inputs=extra[key] if key in extra else {f.suffix[1:]:f.read_bytes() for f in files[key][:2]}
                for ext,blob in inputs.items():
                    path=f"Sound/Voice/{name}.esp/{voice}/{tag.lower()}_{ed.lower()}_{i&0xffffff:08x}_{pos}.{ext}"
                    assets[path]=blob
            info+=cond(72,0x01002b6c if ser else 0x02000805)
            if custom: info+=cond(74,g)
            chunks["DIAL"].append(record("DIAL",d,0,dial)+group(p(d),7,record("INFO",i,0,info)))
    if potion:
        # Separate form to distinguish Ice's gift from all standard healing potions.
        master_data=(ROOT.home()/"Desktop/games/+skyrim/SkyrimSE/Data/Skyrim.esm").read_bytes()
        original=next(a for t,j,_,a in records(master_data) if t=="ALCH" and j==0x3eadd)
        from build import fields
        labels={"EDID":z("CCIceTravelPotion"),"FULL":z("冰霜的疗伤药")}
        item=b"".join(sub(k,labels.get(k,v)) for k,v in fields(original))
        chunks["ALCH"]=[record("ALCH",BASE+0xffe,0,item)]
    body=b"".join(group(k.encode(),0,b"".join(v)) for k,v in chunks.items() if v)
    count=len(list(records(body)))+sum(bool(v) for v in chunks.values())+len(chunks["DIAL"])
    head=sub("HEDR",st.pack("<fII",1.7,count,0xfff))+sub("CNAM",z("Companion Stories "+version))
    for m in ["Skyrim.esm","Dawnguard.esm",master]:
        head+=sub("MAST",z(m))+sub("DATA",bytes(8))
    assets[name+".esp"]=record("TES4",0,0x200,head)+body
    assets["SEQ/"+name+".seq"]=p(QUEST)
    ids=[j for t,j,_,_ in records(body)]
    assert len(ids)==len(set(ids)) and all(QUEST<=j<BASE+0x1000 for j in ids)
    if main: assets["SKSE/Plugins/BSReturn.dll"]=(ROOT/"native/build/windows/x64/release/BSReturn.dll").read_bytes()
    if chapter:
        return assets
    with zipfile.ZipFile(OUT/(name+"-"+VERSION+".zip"),"w",zipfile.ZIP_DEFLATED) as archive:
        for path,data in assets.items(): archive.writestr(path,data)
    print(name,len(ids),len(assets))

if __name__=="__main__":
    header="constexpr bool seranaLine[]={false,"+",".join(str(int(v[2]!="E2")) for v in rows.values())+"};\n"
    for title,keys in groups.items():
        header+=f"constexpr Span {title}{{{int(keys[0][2:])},{int(keys[-1][2:])}}};\n"
    header+="constexpr std::array lessonPrompts{"+",".join(k for k in choices if k.startswith("M"))+"};\n"
    for name,idx in (("topicID",0),("infoID",1),("gateID",2)):
        header+=f"constexpr unsigned {name}[]={{0,"+",".join(hex(forms(n)[idx]-BASE) for n in range(1,len(rows)+1))+"};\n"
    (OUT/"lines.h").write_text(header,encoding="utf8")
    if "--header" in sys.argv:
        sys.exit()
    with ThreadPoolExecutor(4) as pool:
        old=[k for k in rows if k not in extra and int(k[2:])<273]
        files=dict(zip(old,pool.map(lambda k:lips.generate(k,rows[k][1]),old)))
    files.update(magic_audio())
    files.update(magic_audio(5))
    files.update(magic_audio(6))
    if "--lips" not in sys.argv:
        make(True,files)
        make(False,files)
