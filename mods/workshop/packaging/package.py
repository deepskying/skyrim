"""Build the shared workshop package; including the retained divine blood ESP and all its resources."""
from pathlib import Path
import shutil
import zipfile

ROOT = Path(__file__).resolve().parents[1]
MODS = ROOT.parent
VERSION = '2.16.4'
RELEASE = f'AdventureWorkshop-{VERSION}'
OUT = ROOT / 'packaging/release' / RELEASE
PANEL_POWER = 'AdventureWorkshop.esp'

def check_auto_collection(dll, bottles):
    # The legacy bottle-only DLL cannot handle the lesser power in the newer ESP.
    marker = b'MBAutoCollectPower'
    for path in (dll, bottles):
        if marker not in path.read_bytes():
            raise RuntimeError(f'Auto Collect power missing from {path}. Rebuild before packaging.')

def package():
    dll = ROOT / 'native/build/windows/x64/release/EquipmentWorkshop.dll'
    equipment = MODS / 'durability-manager'
    arrows = MODS / 'magic-arrows'
    blood = MODS / 'divine-blood'
    for required in (dll, equipment / 'web/dist/index.html', ROOT / 'packaging' / PANEL_POWER, arrows / 'data/MagicArrows.esp', arrows / 'bottles/data/MagicBottles.esp', blood / 'data/The Blood of Divines.esp', blood / 'data/DivineBlood_DISTR.ini', blood / 'data/SKSE/Plugins/DivineBlood.ini'):
        if not required.is_file():
            raise RuntimeError(f'Missing build output: {required}')
    check_auto_collection(dll, arrows / 'bottles/data/MagicBottles.esp')
    # Use a fresh versioned staging tree so retired JS bundles cannot leak in.
    if OUT.exists():
        assert OUT.resolve().is_relative_to((ROOT / 'packaging/release').resolve())
        shutil.rmtree(OUT)
    plugins = OUT / 'SKSE/Plugins'
    plugins.mkdir(parents=True)
    shutil.copy2(dll, plugins / dll.name)
    for name in ('DurabilityManager.ini', 'DurabilityManager.rules.json'):
        shutil.copy2(equipment / 'packaging' / name, plugins / name)
    # The unified workshop owns its entry key; keep standalone defaults intact.
    config = plugins / 'DurabilityManager.ini'
    config.write_text(config.read_text(encoding='utf-8').replace('Key=F\n', 'Key=A\n', 1), encoding='utf-8')
    for name in ('MagicArrows.ini', 'MagicArrows.rules.json'):
        source = arrows / 'data/SKSE/Plugins' / name
        if source.exists(): shutil.copy2(source, plugins / name)
    shutil.copy2(ROOT / 'packaging' / PANEL_POWER, OUT / PANEL_POWER)
    shutil.copy2(arrows / 'data/MagicArrows.esp', OUT / 'MagicArrows.esp')
    shutil.copy2(arrows / 'bottles/data/MagicBottles.esp', OUT / 'MagicBottles.esp')
    for name in ('meshes', 'textures', 'scripts', 'Scripts'):
        source = arrows / 'data' / name
        if source.exists(): shutil.copytree(source, OUT / name)
    shutil.copytree(blood / 'data', OUT, dirs_exist_ok=True)
    shutil.copy2(blood / 'README.md', OUT / 'DivineBlood-README.md')
    for name in ('EquipmentWorkshop.exchange.json', 'EquipmentWorkshop.exchange.rules.json', 'EquipmentWorkshop.recycling.json', 'EquipmentWorkshop.recycling.rules.json', 'AdventureWorkshop.nutrition.json'):
        shutil.copy2(ROOT / 'data/SKSE/Plugins' / name, plugins / name)
    assert not (OUT / 'SimpleRecycling.esp').exists()
    assert not list(OUT.rglob('zsr*'))
    shutil.copytree(equipment / 'web/dist', OUT / 'PrismaUI/views/DurabilityManager')
    shutil.copytree(equipment / 'web/dist', OUT / 'MeridianUI/equipmentworkshop')
    shutil.copy2(ROOT / 'native/vendor/MeridianUIAPI/LICENSE-MIT', OUT / 'Meridian-SDK-LICENSE.txt')
    shutil.copy2(ROOT / 'README.md', OUT / 'README.md')
    shutil.copy2(ROOT / 'docs/native-recycling-migration.md', OUT / 'NativeRecycling-migration.md')
    (OUT / 'meta.ini').write_text(f'[General]\ngameName=Skyrim Special Edition\nversion={VERSION}\nnotes=Adventure Workshop with Auto Collect lesser power.\n', encoding='utf-8')
    assert [p.name for p in plugins.glob('*.dll')] == ['EquipmentWorkshop.dll']
    assert {p.name for p in OUT.glob('*.esp')} == {PANEL_POWER, 'MagicArrows.esp', 'MagicBottles.esp', 'The Blood of Divines.esp'}
    assert len(list((OUT / 'meshes/DivineBlood').glob('*.nif'))) == 16
    archive = ROOT / 'packaging' / f'{RELEASE}.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
        for source in sorted(OUT.rglob('*')):
            if source.is_file(): z.write(source, source.relative_to(OUT))
    print(archive)

if __name__ == '__main__': package()
