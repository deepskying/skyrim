"""Publish only verified poison/dark assets; protect every unrelated data file."""
import hashlib
import json
import shutil
from paths import DATA, BUILD
from nature_shadow_redesign import STAGE, VERSION, KEYS


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    stage = BUILD/STAGE
    report = json.loads((BUILD/'verification-nature-shadow010.json').read_text(encoding='utf-8'))
    assert report['passed']
    for entry in report['files']:
        assert digest(stage/'meshes/magicarrows'/entry['file'])==entry['sha256']
    wanted = {f'meshes/magicarrows/{key}{suffix}.nif' for key in KEYS for suffix in ('','_flight','_impact')}
    wanted.add('textures/magicarrows/nature-shadow010/facets.dds')
    before = {p.relative_to(DATA).as_posix():digest(p) for p in DATA.rglob('*') if p.is_file()}
    for source in stage.rglob('*'):
        if not source.is_file():
            continue
        rel = source.relative_to(stage).as_posix()
        if rel not in wanted:
            assert (DATA/rel).is_file() and digest(DATA/rel)==digest(source), ('Shared resource changed',rel)
    for rel in sorted(wanted):
        dest = DATA/rel
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(stage/rel,dest)
    after = {p.relative_to(DATA).as_posix():digest(p) for p in DATA.rglob('*') if p.is_file()}
    assert set(after)==set(before)|wanted
    assert all(after[rel]==hashvalue for rel,hashvalue in before.items() if rel not in wanted)
    assert all(after[rel]==digest(stage/rel) for rel in wanted)
    result = dict(version=VERSION,files={rel:after[rel] for rel in sorted(wanted)},
                  protected_files_unchanged=len(set(before)-wanted),in_game_tested=False)
    (BUILD/'nature-shadow-stage.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    print(json.dumps(result,indent=2))


if __name__=='__main__':
    main()
