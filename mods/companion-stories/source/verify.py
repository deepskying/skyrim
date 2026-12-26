"""Verify emitted INFO, subtitles, script dependency, voice assets and optional deployed files."""
import io
import wave
import zipfile
from pathlib import Path
from pack import OUT, rows, records, BASE, QUEST, p, choices, groups, lips, VERSION, silence
from build import fields

MO=Path.home()/"Desktop/games/+skyrim/MO2"
mods={"BingShuangReturn":"随从模组-冰霜-BingShuang","CompanionStories":"随从剧情-同行故事-CompanionStories"}
def verify(deployed=False):
    seen=set()
    for plugin,folder in mods.items():
        with zipfile.ZipFile(OUT/(plugin+"-"+VERSION+".zip")) as archive:
            assert archive.testzip() is None
            files={f:archive.read(f) for f in archive.namelist()}
        if deployed:
            for f,data in files.items():
                assert (MO/"mods"/folder/f).read_bytes()==data,f
        entries=list(records(files[plugin+".esp"]))
        if plugin=="BingShuangReturn":
            assert files["SKSE/Plugins/BSReturn.dll"]==(OUT.parent/"native/build/windows/x64/release/BSReturn.dll").read_bytes()
        assert entries[0][2]&0x200
        assert files["SEQ/"+plugin+".seq"]==p(QUEST)
        assert [v for k,v in fields(entries[0][-1]) if k=="MAST"]==[b"Skyrim.esm\0",b"Dawnguard.esm\0",b"BingShuang.esp\0"]
        index={j:(t,dict(fields(data))) for t,j,_,data in entries[1:]}
        assert len(index)==len(entries)-1
        tag=index[QUEST][1]["EDID"][:-1].decode().lower()
        for t,j,_,data in entries:
            if t!="INFO":continue
            n=j-BASE-0xa00
            topic=index[j+0x100 if n>=256 else j-0x100][1]
            assert topic["QNAM"]==p(QUEST)
            assert dict(fields(data))["TPIC"]==p(j+0x100 if n>=256 else j-0x100)
            if plugin=="BingShuangReturn":
                assert index[j+0x100][0]=="GLOB" and index[j+0x200][0]=="DLBR"
            elif (choice:=next((k for k in choices if groups[k]==[f"CS{n:03}"]),None)):
                assert topic["SNAM"]==b"CUST" and topic["FULL"][:-1].decode()==choices[choice]
                assert index[j+0x200][0]=="GLOB" and index[j+0x300][0]=="DLBR"
                assert topic["BNAM"]==p(j+0x300) and index[j+0x300][1]["SNAM"]==p(j+0x100)
                assert dict(fields(data))["CTDA"][8:16]==p(74)+p(j+0x200)
            else:
                assert topic["SNAM"]==b"SCEN"
            for pos,text in enumerate([x for k,x in fields(data) if k=="NAM1"],1):
                key=f"CS{n+pos-1:03}"
                assert key not in seen and rows[key][0]==text[:-1].decode()
                seen.add(key)
                role="BSIceVoice" if rows[key][2]=="E2" else "DLC1SeranaVoice"
                stem=f"Sound/Voice/{plugin}.esp/{role}/{tag}_{topic['EDID'][:-1].decode().lower()}_{j&0xffffff:08x}_{pos}"
                with wave.open(io.BytesIO(files[stem+".wav"])) as w:
                    assert (w.getframerate(),w.getnchannels(),w.getsampwidth())==(44100,1,2)
                    if n>272:
                        assert files[stem+".wav"]==silence(rows[key][0]) and stem+".lip" not in files
                    else:
                        lips.validate(files[stem+".lip"],w.getnframes()/44100)
        if deployed:
            profile=MO/"profiles/dev"
            for file,line in [("modlist","+"+folder),("plugins","*"+plugin+".esp"),("loadorder",plugin+".esp")]:
                assert (profile/(file+".txt")).read_text("utf-8-sig").splitlines().count(line)==1,line
    assert seen==set(rows)
    if deployed:
        assert (MO/"mods"/mods["BingShuangReturn"]/"Scripts/BS00Bridge.pex").is_file()
    print("Verified",len(seen),"responses, 272 voiced,",len(seen)-272,"silent. Installed:",deployed)

if __name__=="__main__":
    import sys
    verify("--installed" in sys.argv)
