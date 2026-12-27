"""Install the three additive Claw components without replacing follower plugins."""
from datetime import datetime
import os
import shutil
import subprocess
import sys
import time
import zipfile
from claw_pack import MO, VERSION, archive, parts, verify, folder, records, QUEST

class InUse(RuntimeError):
    pass

def busy():
    tasks=subprocess.check_output(["tasklist","/fo","csv"]).lower()
    return any(item in tasks for item in (b"modorganizer.exe",b"skyrimse.exe",b"skse64_loader.exe",b"creationkit.exe"))

def offline():
    if busy():
        raise InUse("MO2, Skyrim or Creation Kit is running")

def old_assets(name,current,version):
    previous=folder/f"{name}-{version}.zip"
    if not previous.exists():
        return {}
    with zipfile.ZipFile(previous) as z:
        assets={k:z.read(k) for k in z.namelist()}
    def index(data):
        return {fid:(t,f,body) for t,fid,f,body in records(data) if fid not in (0,QUEST)}
    assert index(assets[name+".esp"]).items() <= index(current.read(name+".esp")).items()
    for k,v in assets.items():
        if k.endswith((".wav",".lip",".seq")):
            assert current.read(k)==v,k
    return assets

def prepare():
    verify()
    delta={}
    profile=MO/"profiles/dev"
    modlist=(profile/"modlist.txt").read_text("utf-8-sig").splitlines()
    for name,_,master,_,_,mod in parts:
        root=MO/"mods"/mod
        assert root.resolve()==root and modlist.count("+"+mod)==1
        with zipfile.ZipFile(archive(name)) as z:
            old=[old_assets(name,z,v) for v in ("0.5.0","0.6.0")]
            for item in z.namelist():
                dest=root/item
                assert dest.is_relative_to(root) and dest.resolve()==dest
                data=z.read(item)
                if dest.exists():
                    actual=dest.read_bytes()
                    if actual!=data:
                        assert any(actual==a.get(item) for a in old),dest
                        delta[dest]=(actual,data)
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
        prior=next((v for v in (b"version=0.4.1",b"version=0.5.0",b"version=0.6.0") if v in old.splitlines()),None)
        assert prior
        delta[meta]=(old,old.replace(prior,version))
    print(len(delta),"pending files",flush=True)
    return delta

def install(delta):
    offline()
    if not delta:
        verify(True)
        return
    backup=MO.parent/"mod-backups"/datetime.now().strftime("CSClaw-before-070-%Y%m%d-%H%M%S-%f")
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
        offline()
        for idx,(path,(prior,data)) in enumerate(delta.items()):
            if idx%100==0 or path.suffix in (".txt",".ini"):
                offline()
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
        while True:
            try:
                offline()
                time.sleep(6)
                offline()
                install(prepare())
                break
            except InUse:
                time.sleep(4)
    elif sys.argv[1:]==["--apply"]:
        install(pending)
