"""Install the three additive Claw components without replacing follower plugins."""
from datetime import datetime
import os
import shutil
import subprocess
import sys
import time
import zipfile
from claw_pack import MO, VERSION, archive, parts, verify

def busy():
    tasks=subprocess.check_output(["tasklist","/fo","csv"]).lower()
    return any(item in tasks for item in (b"modorganizer.exe",b"skyrimse.exe",b"skse64_loader.exe",b"creationkit.exe"))

def prepare():
    verify()
    delta={}
    profile=MO/"profiles/dev"
    modlist=(profile/"modlist.txt").read_text("utf-8-sig").splitlines()
    for name,_,master,_,_,mod in parts:
        root=MO/"mods"/mod
        assert root.resolve()==root and modlist.count("+"+mod)==1
        with zipfile.ZipFile(archive(name)) as z:
            for item in z.namelist():
                dest=root/item
                assert dest.is_relative_to(root) and dest.resolve()==dest
                data=z.read(item)
                if dest.exists():
                    assert dest.read_bytes()==data,dest
                else:
                    delta[dest]=(None,data)
    for file,prefix in (("plugins",b"*"),("loadorder",b"")):
        path=profile/(file+".txt")
        before=path.read_bytes()
        after=before
        nl=b"\r\n" if b"\r\n" in before else b"\n"
        for name,_,master,_,_,_ in parts:
            assert prefix+master.encode() in before.splitlines()
            entry=prefix+name.encode()+b".esp"
            if entry not in before.splitlines():
                assert name.encode()+b".esp" not in before.splitlines()
                after=after.rstrip(b"\r\n")+nl+entry+nl
        if after!=before:
            delta[path]=(before,after)
    meta=MO/"mods"/parts[0][-1]/"meta.ini"
    old=meta.read_bytes()
    version=b"version="+VERSION.encode()
    if version not in old.splitlines():
        assert b"version=0.4.1" in old.splitlines()
        delta[meta]=(old,old.replace(b"version=0.4.1",version))
    print(len(delta),"pending files",flush=True)
    return delta

def install(delta):
    assert not busy()
    if not delta:
        verify(True)
        return
    backup=MO.parent/"mod-backups"/datetime.now().strftime("CSClaw-before-050-%Y%m%d-%H%M%S")
    backup.mkdir()
    print("Backup",backup,flush=True)
    for path,(prior,data) in delta.items():
        rel=path.relative_to(MO)
        if prior is not None:
            previous=backup/"previous"/rel
            previous.parent.mkdir(parents=True,exist_ok=True)
            shutil.copy2(path,previous)
            assert previous.read_bytes()==prior
        stage=backup/"stage"/rel
        stage.parent.mkdir(parents=True,exist_ok=True)
        stage.write_bytes(data)
    (backup/"added.txt").write_text("\n".join(str(k.relative_to(MO)) for k,(old,_) in delta.items()
                                            if old is None),"utf8")
    changed=[]
    try:
        assert not busy()
        for path,(prior,data) in delta.items():
            stage=backup/"stage"/path.relative_to(MO)
            path.parent.mkdir(parents=True,exist_ok=True)
            if prior is None:
                # On Windows rename refuses to replace a concurrently created file.
                stage.rename(path)
            else:
                assert path.read_bytes()==prior
                os.replace(stage,path)
            changed.append(path)
        verify(True)
    except BaseException:
        for path in reversed(changed):
            old,data=delta[path]
            if path.read_bytes()!=data: continue
            if old is None: path.unlink()
            else: shutil.copy2(backup/"previous"/path.relative_to(MO),path)
        raise
    print("Completed",VERSION,flush=True)

if __name__=="__main__":
    if not __debug__ or os.name!="nt":
        raise RuntimeError("Requires Windows and enabled assertions")
    pending=prepare()
    if sys.argv[1:]==["--after-exit"]:
        print("Waiting for MO2, Skyrim and CK to exit",flush=True)
        while busy():
            time.sleep(4)
        install(prepare())
    elif sys.argv[1:]==["--apply"]:
        install(pending)
