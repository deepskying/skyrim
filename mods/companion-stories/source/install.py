"""First install on the local dev profile, without replacing follower assets."""
from datetime import datetime
from pathlib import Path
import shutil, subprocess, zipfile
from verify import MO, mods, OUT, verify, VERSION

def offline():
    processes=subprocess.check_output(["tasklist","/fo","csv"]).lower()
    if any(app in processes for app in (b"modorganizer.exe",b"skyrimse.exe",b"creationkit.exe",b"skse64_loader.exe")):
        raise RuntimeError("Exit MO2, Skyrim and CK before installing")

def install():
    offline()
    verify()
    dev=MO/"profiles/dev"
    bing=MO/"mods"/mods["BingShuangReturn"]
    shared=MO/"mods"/mods["CompanionStories"]
    assert dev.resolve()==dev and bing.resolve()==bing and not shared.exists()
    assert (bing/"Scripts/BS00Bridge.pex").is_file()
    assert any(line.startswith(("version=2.2.", "version=2.3.", "version=2.4."))
               for line in (bing/"meta.ini").read_text("utf-8-sig").splitlines())
    files={}
    for name,folder in mods.items():
        with zipfile.ZipFile(OUT/f"{name}-{VERSION}.zip") as archive:
            for item in archive.namelist():
                dest=MO/"mods"/folder/item
                assert dest.resolve()==dest and dest.is_relative_to(MO/"mods"/folder)
                assert not dest.exists()
                files[dest]=archive.read(item)
    files[shared/"meta.ini"]=b"[General]\r\ngameName=SkyrimSE\r\nmodid=0\r\nversion="+VERSION.encode()+b"\r\n"
    changes={}
    for name in ("modlist","plugins","loadorder"):
        target=dev/(name+".txt")
        data=target.read_bytes()
        nl=b"\r\n" if b"\r\n" in data else b"\n"
        assert b"CompanionStories" not in data and b"BingShuangReturn" not in data
        if name=="modlist":
            existing=("+"+bing.name).encode()
            assert data.splitlines().count(existing)==1
            changes[target]=data.replace(existing,("+"+shared.name).encode()+nl+existing,1)
        else:
            prefix=b"*" if name=="plugins" else b""
            assert prefix+b"BingShuang.esp" in data.splitlines()
            changes[target]=data.rstrip(b"\r\n")+nl+b"".join(prefix+s.encode()+b".esp"+nl for s in mods)
    backup=MO.parent/"mod-backups"/datetime.now().strftime(f"CompanionStories-{VERSION}-%Y%m%d-%H%M%S")
    backup.mkdir()
    for path in changes:shutil.copy2(path,backup/path.name)
    (backup/"added.txt").write_text("\n".join(str(p.relative_to(MO)) for p in files),"utf8")
    print("Backup:",backup)
    offline()
    written=[]
    try:
        for path,data in files.items():
            path.parent.mkdir(parents=True,exist_ok=True)
            with path.open("xb") as f:
                written.append(path)
                f.write(data)
        for path,data in changes.items():path.write_bytes(data)
        verify(True)
    except BaseException:
        for path in changes:shutil.copy2(backup/path.name,path)
        for path in written:
            if path.read_bytes()==files[path]:path.unlink()
        raise
if __name__=="__main__":
    if not __debug__:raise RuntimeError("Assertions required")
    install()
