"""Read-only MO2 localization audit. Reports and plans are written under output/."""
from __future__ import annotations
import collections
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools/weapon-balancer'))
sys.path.insert(0, str(REPO / 'mods/magic-arrows/source'))
import esp
import bsa_reference

MO = Path(r'C:\Users\linos\Desktop\games\+skyrim\MO2')
OUT = REPO / 'output/chs-patcher'
MOD = '汉化补全-启用模组简体中文-Mod CHS'
CN = re.compile(r'[\u3400-\u9fff]')
EN = re.compile(r'[A-Za-z]{3,}')
FIELDS = {b'FULL', b'DESC'}
EXTRA = {b'INFO': {b'NAM1', b'RNAM'}, b'QUST': {b'CNAM', b'NNAM'},
         b'MESG': {b'ITXT'}, b'MGEF': {b'DNAM'}, b'NPC_': {b'SHRT'}}
DISPLAY = set('WEAP ARMO AMMO ALCH INGR BOOK MISC KEYM SLGM SPEL MGEF ENCH SHOU PERK ACTI CONT DOOR FURN FLOR TREE NPC_ RACE QUST LCTN CELL WRLD MESG LSCR INFO DIAL'.split())

def save(name, value):
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / name).write_text(json.dumps(value, ensure_ascii=False, indent=2), encoding='utf-8')

def inventory():
    selected = next(s.split('=', 1)[1].removeprefix('@ByteArray(').removesuffix(')')
                    for s in (MO / 'ModOrganizer.ini').read_text(encoding='utf-8-sig').splitlines()
                    if s.startswith('selected_profile='))
    profile = MO / 'profiles' / selected
    mods = [s[1:] for s in (profile / 'modlist.txt').read_text(encoding='utf-8-sig').splitlines()
            if s.startswith('+') and s[1:] != MOD]
    roots = [MO / 'overwrite'] + [MO / 'mods' / m for m in mods] + [MO.parent / 'SkyrimSE/Data']
    variants = collections.defaultdict(list)
    assets = {}
    for root in roots:
        if not root.is_dir():
            continue
        for p in root.iterdir():
            if p.is_file() and p.suffix.lower() in ('.esp', '.esm', '.esl'):
                variants[p.name.lower()].append(p)
        for dirname in ('strings', 'interface/translations'):
            folder = root / dirname
            if folder.is_dir():
                for p in folder.iterdir():
                    if p.is_file():
                        assets.setdefault(f'{dirname}/{p.name}'.lower(), p)
    active = [s[1:] for s in (profile / 'plugins.txt').read_text(encoding='utf-8-sig').splitlines()
              if s.startswith('*')]
    official = ['Skyrim.esm', 'Update.esm', 'Dawnguard.esm', 'HearthFires.esm', 'Dragonborn.esm']
    active = list(dict.fromkeys(official + active))
    order = [s.strip().lstrip('*') for s in (profile / 'loadorder.txt').read_text(encoding='utf-8-sig').splitlines()
             if s.strip() and not s.startswith('#')]
    rank = {s.lower(): n for n, s in enumerate(order)}
    active.sort(key=lambda n: rank.get(n.lower(), -1))
    return profile, mods, roots, variants, assets, active

def string_table(data, long=False):
    count, size = struct.unpack_from('<II', data)
    base = 8 + 8 * count
    assert base + size == len(data)
    result = {}
    for i in range(count):
        sid, offset = struct.unpack_from('<II', data, 8 + 8 * i)
        start = base + offset
        if long:
            n = struct.unpack_from('<I', data, start)[0]
            raw = data[start + 4:start + 4 + n].rstrip(b'\0')
        else:
            raw = data[start:data.index(0, start)]
        result[sid] = raw.decode('utf-8')
    return result

def read_ui(path):
    raw = path.read_bytes()
    if raw.startswith((b'\xff\xfe', b'\xfe\xff')):
        return raw.decode('utf-16'), 'utf-16'
    return raw.decode('utf-8-sig'), 'utf-8-sig'

def ui_pairs(text):
    result = {}
    for line in text.splitlines():
        if line.startswith('$') and '\t' in line:
            k, v = line.split('\t', 1)
            result[k] = v
    return result

def text_fields(sig, payload, localized=False, tables=None):
    occurrence = collections.Counter()
    for sub, raw in esp.iter_subrecords(payload):
        n = occurrence[sub]
        occurrence[sub] += 1
        if sub not in FIELDS | EXTRA.get(sig, set()):
            continue
        # DESC is not a string in every record; only these known schemas use it.
        if sub == b'DESC' and sig not in {b'BOOK', b'MESG', b'LSCR', b'RACE', b'SPEL', b'PERK', b'WEAP', b'ARMO', b'AMMO', b'ALCH', b'INGR', b'SHOU', b'ENCH'}:
            continue
        if localized:
            if len(raw) != 4:
                continue
            sid = struct.unpack('<I', raw)[0]
            ext = 'strings'
            if sub in (b'DESC', b'NAM1', b'CNAM') or (sig == b'MGEF' and sub == b'DNAM'):
                ext = 'ilstrings' if sig == b'INFO' else 'dlstrings'
            text = (tables or {}).get(ext, {}).get(sid, '')
        else:
            if not raw or not raw.endswith(b'\0'):
                continue
            try:
                text = raw[:-1].decode('utf-8')
            except UnicodeDecodeError:
                continue  # Keep malformed/binary/legacy fields for separate inspection.
        if text:
            yield sub.decode(), n, text

def format_tokens(text):
    return sorted(re.findall(r'<[^>]+>|\{[^}]*\}|%[-+0-9.]*[sdif]|\[\d+\]|\\n|\\r', text))

def compatible(a, b):
    return bool(CN.search(b)) and format_tokens(a) == format_tokens(b)

def main():
    profile, mods, roots, variants, assets, active = inventory()
    dictionary = collections.defaultdict(set)
    vanilla = collections.defaultdict(collections.Counter)
    archive = MO.parent / 'SkyrimSE/Data/Skyrim - Interface.bsa'
    archive_entries = bsa_reference.entries(archive)
    table_cache = {}
    def table(stem, ext, vanilla=False):
        key = f'strings/{stem.lower()}_english.{ext}'
        cache_key = (key, vanilla)
        if cache_key not in table_cache:
            raw = None
            if vanilla and key in archive_entries:
                raw = bsa_reference.extract(archive, key)
            elif key in assets:
                raw = assets[key].read_bytes()
            elif key in archive_entries:
                raw = bsa_reference.extract(archive, key)
            table_cache[cache_key] = string_table(raw, ext != 'strings') if raw else {}
        return table_cache[cache_key]

    for key, path in assets.items():
        if not key.startswith('strings/') or '_english.' not in key:
            continue
        stem, ext = path.name.lower().rsplit('_english.', 1)
        try:
            english = table(stem, ext, True)
            chinese = table(stem, ext)
            for sid, source in english.items():
                target = chinese.get(sid, '')
                if EN.search(source) and not CN.search(source) and compatible(source, target):
                    dictionary[source].add(target)
                    vanilla[source][target] += 1
        except (ValueError, UnicodeError, AssertionError, struct.error):
            pass

    winners = {}
    history = collections.defaultdict(lambda: [set(), set()])
    plugin_meta = {}
    errors = []
    for name in active:
        paths = variants.get(name.lower(), [])
        if not paths:
            errors.append({'plugin': name, 'error': 'missing plugin'})
            continue
        header = esp.read_header(paths[0])
        plugin_meta[name] = {'path': str(paths[0]), 'sha256': hashlib.sha256(paths[0].read_bytes()).hexdigest(),
                             'localized': header['localized']}
        for vi, path in enumerate(paths):
            h = esp.read_header(path)
            masters = h['masters'] + [name]
            tables = {ext: table(path.stem, ext) for ext in ('strings', 'dlstrings', 'ilstrings')} if h['localized'] else {}
            for sig, form, flags, ver, payload in esp.iter_records(path.read_bytes()):
                mi = form >> 24
                if sig == b'TES4' or mi >= len(masters):
                    continue
                owner = (masters[mi].lower(), form & 0xffffff)
                fields = list(text_fields(sig, payload, h['localized'], tables))
                for sub, occurrence, text in fields:
                    key = (*owner, sig.decode(), sub, occurrence)
                    if CN.search(text):
                        history[key][1].add(text)
                    elif EN.search(text):
                        history[key][0].add(text)
                if vi == 0:
                    winners[owner] = {'plugin': name, 'sig': sig.decode(), 'form': f'{form:08X}',
                                      'owner': owner[0], 'id': owner[1], 'flags': flags,
                                      'fields': fields, 'deleted': bool(flags & 0x20)}
    # Learn only unambiguous pairs for the same record and text field across enabled sources.
    for key, (sources, targets) in history.items():
        if key[3] not in ('FULL', 'SHRT'):
            continue
        if len(sources) == len(targets) == 1:
            source, target = next(iter(sources)), next(iter(targets))
            if compatible(source, target):
                dictionary[source].add(target)
    glossary = {k: next(iter(v)) for k, v in dictionary.items() if len(v) == 1}
    # Prefer the installed game's official terminology where other mods disagree.
    for source, targets in vanilla.items():
        glossary[source] = targets.most_common(1)[0][0]
    candidates = []
    for record in winners.values():
        if record['deleted'] or record['sig'] not in DISPLAY:
            continue
        for field, occurrence, text in record['fields']:
            visible = re.sub(r'<[^>]+>', '', text)
            if not EN.search(visible) or CN.search(visible):
                continue
            internal = (record['sig'] == 'QUST' and field == 'FULL') or bool(re.search(r'[_]|(?<=[a-z])[A-Z][a-z]+[A-Z]', visible))
            internal |= bool(record['flags'] & 4 and record['sig'] in ('ARMO', 'WEAP', 'AMMO'))
            row = {k: record[k] for k in ('plugin', 'sig', 'form', 'owner', 'id')}
            row.update(field=field, occurrence=occurrence, source=text, suggested=glossary.get(text), internal=bool(internal), localized=plugin_meta[record['plugin']]['localized'])
            candidates.append(row)

    ui = []
    for key, path in assets.items():
        if not key.startswith('interface/translations/') or not key.endswith('_english.txt'):
            continue
        try:
            text, enc = read_ui(path)
            values = ui_pairs(text)
            chinese_path = assets.get(key.replace('_english.txt', '_chinese.txt'))
            chinese = ui_pairs(read_ui(chinese_path)[0]) if chinese_path else {}
            for token, value in values.items():
                if EN.search(value) and not CN.search(value):
                    target = chinese.get(token, '')
                    if not compatible(value, target):
                        target = glossary.get(value)
                    ui.append(dict(path=key, source_path=str(path), key=token, source=value, suggested=target,
                                   encoding=enc))
        except UnicodeError as exc:
            errors.append({'file': str(path), 'error': str(exc)})
    save('audit.json', dict(profile=str(profile), enabled_mods=len(mods), active_plugins=len(active),
                            plugins=plugin_meta, candidates=candidates, ui=ui, errors=errors))
    save('glossary.json', glossary)
    counts = collections.Counter(r['plugin'] for r in candidates if not r['internal'])
    print(json.dumps(dict(candidates=len(candidates), visible=sum(not r['internal'] for r in candidates),
                         exact_matches=sum(bool(r['suggested']) for r in candidates), ui=len(ui),
                         ui_matches=sum(bool(r['suggested']) for r in ui), dictionary=len(glossary),
                         top=counts.most_common(25), errors=errors), ensure_ascii=False, indent=2))

if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    main()
