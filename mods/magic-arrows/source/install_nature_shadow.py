"""Backed-up, process-gated arrow update for the existing unified MO2 workshop."""
import datetime
import hashlib
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path
from paths import ROOT, REPO, BUILD, MODS, GAME


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def require_game_closed():
    result = subprocess.run(['powershell','-NoProfile','-Command',
                             'Get-Process SkyrimSE,skse64_loader -ErrorAction SilentlyContinue | Select-Object -ExpandProperty ProcessName'],
                            capture_output=True,text=True)
    if result.stdout.strip():
        raise SystemExit('Game is running. Close Skyrim before installing this prepared update. No installed files changed.')


def main():
    ghostflame = '--shadow-ghostflame' in sys.argv
    version = '2.5.6' if ghostflame else '2.5.5'
    check_only = '--check' in sys.argv
    if not check_only:
        require_game_closed()
    settings = (MODS.parent/'ModOrganizer.ini').read_text(encoding='utf-8-sig')
    match = re.search(r'^selected_profile=@ByteArray\((.+)\)$',settings,re.M)
    assert match, 'Cannot resolve active MO2 profile'
    profile = MODS.parent/'profiles'/match.group(1)
    profile_before = {p:p.read_bytes() for p in (profile/'modlist.txt',profile/'plugins.txt',profile/'loadorder.txt')}
    active = [line[1:] for line in profile_before[profile/'modlist.txt'].decode('utf-8-sig').splitlines() if line.startswith('+')]

    def winner(rel):
        paths = [MODS.parent/'overwrite'/rel]+[MODS/name/rel for name in active]+[GAME/'Data'/rel]
        return next((p for p in paths if p.is_file()),None)

    rel_dll = Path('SKSE/Plugins/EquipmentWorkshop.dll')
    current_dll = winner(rel_dll)
    assert current_dll is not None
    target = current_dll.parents[2]
    assert target.parent==MODS and target.name in active
    release = REPO/'mods/workshop/packaging/release'/('EquipmentWorkshop-'+version)
    report = json.loads((BUILD/('ghostflame-stage.json' if ghostflame else 'nature-shadow-stage.json')).read_text(encoding='utf-8'))
    verification = json.loads((BUILD/'verification.json').read_text(encoding='utf-8'))
    assert verification['passed']
    names = json.loads((BUILD/'nature-shadow-name-patch.json').read_text(encoding='utf-8')) if not ghostflame else None
    expected = dict(report['files'])
    if not ghostflame:
        expected['MagicArrows.esp'] = names['sha256']
    expected[rel_dll.as_posix()] = digest(release/rel_dll)
    for rel,sha in expected.items():
        assert digest(release/rel)==sha, ('Release changed',rel)
        resolved = winner(rel)
        assert resolved is None or resolved==target/rel, ('Another mod overrides the update',rel,resolved)
    if not ghostflame:
        assert digest(target/'MagicArrows.esp') in (names['original_sha256'],names['sha256']), 'Installed ESP differs from the verified original; inspect before updating'
    binary = (release/rel_dll).read_bytes()
    assert all(name.encode('utf-8') in binary for name in ('毒棘箭','幽影箭'))
    meta = target/'meta.ini'
    old_meta = meta.read_text(encoding='utf-8-sig')
    assert re.search(r'^version=.*$',old_meta,re.M)
    new_meta = re.sub(r'^version=.*$', 'version='+version,old_meta,flags=re.M).encode('utf-8')
    expected['meta.ini'] = hashlib.sha256(new_meta).hexdigest()
    if check_only:
        print(json.dumps(dict(check_passed=True,installed_files_changed=False,target=str(target),
                              version=version,update_files=sorted(expected)),ensure_ascii=False,indent=2))
        return
    before = {p.relative_to(target).as_posix():digest(p) for p in target.rglob('*') if p.is_file()}
    backup = GAME.parent/'mod-backups'/('EquipmentWorkshop-'+version+('-ghostflame-' if ghostflame else '-arrows-')+datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
    backup.mkdir(parents=True,exist_ok=False)
    added = []
    for rel in expected:
        dest = target/rel
        assert dest.resolve().is_relative_to(target.resolve())
        if dest.is_file():
            saved = backup/rel
            saved.parent.mkdir(parents=True,exist_ok=True)
            shutil.copy2(dest,saved)
            assert digest(saved)==before[rel]
        else:
            added.append(rel)
    require_game_closed()
    try:
        for rel in expected:
            dest = target/rel
            dest.parent.mkdir(parents=True,exist_ok=True)
            pending = dest.with_name(dest.name+'.nature-shadow-pending')
            if rel=='meta.ini':
                pending.write_bytes(new_meta)
            else:
                shutil.copy2(release/rel,pending)
            pending.replace(dest)
        after = {p.relative_to(target).as_posix():digest(p) for p in target.rglob('*') if p.is_file()}
        assert set(after)==set(before)|set(expected)
        assert all(after[rel]==sha for rel,sha in expected.items())
        assert all(after[rel]==sha for rel,sha in before.items() if rel not in expected)
        assert all(p.read_bytes()==data for p,data in profile_before.items())
    except BaseException:
        for rel in expected:
            dest = target/rel
            if (backup/rel).is_file():shutil.copy2(backup/rel,dest)
            elif rel in added:dest.unlink(missing_ok=True)
            dest.with_name(dest.name+'.nature-shadow-pending').unlink(missing_ok=True)
        raise
    result = dict(version=version,resource_version=report['version'],installed=str(target),backup=str(backup),
                  files=expected,new_files=added,protected_files_unchanged=len(set(before)-set(expected)),
                  profile_unchanged=True,in_game_tested=False)
    for path in (BUILD/('ghostflame-installation.json' if ghostflame else 'nature-shadow-installation.json'),backup/'installation.json'):
        path.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(result,ensure_ascii=False,indent=2))


if __name__=='__main__':
    main()
