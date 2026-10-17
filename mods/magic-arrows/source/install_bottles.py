"""Backed-up installation of bottle DLL, ESL and UI into the active workshop."""
import datetime
import hashlib
import json
import re
import shutil
import subprocess
import sys
from paths import ROOT, MODS, REPO


def install():
    running = subprocess.run(['powershell', '-NoProfile', '-Command',
                              'if(Get-Process SkyrimSE -ErrorAction SilentlyContinue){exit 1}'], capture_output=True)
    if running.returncode:
        raise RuntimeError('Exit Skyrim before updating the workshop DLL')
    ini = (MODS.parent / 'ModOrganizer.ini').read_text(encoding='utf-8-sig')
    profile = MODS.parent / 'profiles' / re.search(r'^selected_profile=@ByteArray\((.+)\)$', ini, re.M)[1]
    enabled = [s[1:] for s in (profile / 'modlist.txt').read_text(encoding='utf-8-sig').splitlines() if s.startswith('+')]
    dll = 'SKSE/Plugins/EquipmentWorkshop.dll'
    target = next(MODS / name for name in enabled if (MODS / name / dll).is_file())
    files = {dll: REPO / 'mods/workshop/native/build/windows/x64/release/EquipmentWorkshop.dll',
             'MagicBottles.esp': ROOT / 'bottles/data/MagicBottles.esp'}
    ui = REPO / 'mods/durability-manager/web/dist'
    assert (ui / 'index.html').is_file()
    for folder in ['MeridianUI/equipmentworkshop', 'PrismaUI/views/DurabilityManager']:
        for source in ui.rglob('*'):
            if source.is_file():
                files[f'{folder}/{source.relative_to(ui).as_posix()}'] = source
    for name, source in files.items():
        assert source.is_file(), source
        assert not (MODS.parent / 'overwrite' / name).exists(), name
        winner = next((MODS / n for n in enabled if (MODS / n / name).is_file()), target)
        assert winner == target, f'Unexpected override: {name}'
    backup = MODS.parent.parent / 'mod-backups' / ('MagicBottles-2.5.4-' + datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
    backup.mkdir(parents=True, exist_ok=False)
    originals = {}; added = []
    def preserve(path, name):
        if path in originals:
            return
        originals[path] = path.read_bytes() if path.exists() else None
        if path.exists():
            saved = backup / name; saved.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(path, saved)
        else:
            added.append(str(path))
    try:
        for name, source in files.items():
            destination = target / name; preserve(destination, 'mod/' + name)
            destination.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(source, destination)
            assert hashlib.sha256(source.read_bytes()).digest() == hashlib.sha256(destination.read_bytes()).digest()
        meta = target / 'meta.ini'
        if meta.exists():
            preserve(meta, 'mod/meta.ini')
            meta.write_text(re.sub(r'^version=.*$', 'version=2.5.4', meta.read_text(encoding='utf-8-sig'), flags=re.M), encoding='utf-8')
        for name, entry in ([] if '--resources-only' in sys.argv else [('plugins.txt', '*MagicBottles.esp'), ('loadorder.txt', 'MagicBottles.esp')]):
            path = profile / name; preserve(path, 'profile/' + name)
            lines = path.read_text(encoding='utf-8-sig').splitlines() if path.exists() else []
            if not any(line.lstrip('*').lower() == 'magicbottles.esp' for line in lines):
                index = next((i + 1 for i, line in enumerate(lines) if line.lstrip('*').lower() == 'magicarrows.esp'), len(lines))
                lines.insert(index, entry)
            else:
                lines = [entry if line.lstrip('*').lower() == 'magicbottles.esp' else line for line in lines]
            path.write_text('\n'.join(lines) + '\n', encoding='utf-8-sig')
        report = dict(version='2.5.4', target=str(target), profile=str(profile), backup=str(backup),
                      updated=sorted(files), new_files=added, profile_changed='--resources-only' not in sys.argv, in_game_tested=False)
        (backup / 'installation.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
        print(json.dumps(report, ensure_ascii=True, indent=2))
    except BaseException:
        for path, contents in originals.items():
            if contents is None:
                path.unlink(missing_ok=True)
            else:
                path.write_bytes(contents)
        raise


if __name__ == '__main__':
    install()
