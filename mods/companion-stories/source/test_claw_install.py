"""Exercise first install, interrupted writes and upgrades on a disposable dev profile."""
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
import shutil
import zipfile

import claw_pack as pack
import claw_install as installer

def test_install():
    real = pack.MO
    for upgrade in (None, "0.5.0", "0.6.0"):
        with TemporaryDirectory(dir=pack.folder) as tmp:
            mo = Path(tmp) / "MO2"
            profile = mo / "profiles/dev"
            profile.mkdir(parents=True)
            (mo.parent / "mod-backups").mkdir()
            for modfile in ("loadorder.txt", "plugins.txt", "modlist.txt"):
                shutil.copy2(real / "profiles/dev" / modfile, profile / modfile)
            for name,_,_,_,_,mod in pack.parts:
                dest = mo / "mods" / mod
                dest.mkdir(parents=True)
                if upgrade:
                    with zipfile.ZipFile(pack.folder / (name+"-"+upgrade+".zip")) as z:
                        z.extractall(dest)
            meta = mo / "mods" / pack.parts[0][-1] / "meta.ini"
            meta.write_bytes(("version="+(upgrade or "0.4.1")+"\r\n").encode())
            with patch.object(pack,"MO",mo), patch.object(installer,"MO",mo):
                delta = installer.prepare()
                # Simulate MO2 launching after part of the data has been placed.
                with patch.object(installer,"busy",side_effect=[False,False,False,True]):
                    try:
                        installer.install(delta)
                    except installer.InUse:
                        pass
                    else:
                        raise AssertionError("Installation ignored a restart")
                for path,(before,_) in delta.items():
                    assert (path.read_bytes() if path.exists() else None)==before,path
                with patch.object(installer,"busy",return_value=False):
                    installer.install(installer.prepare())
                    assert not installer.prepare()

if __name__=="__main__":
    test_install()
