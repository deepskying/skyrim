"""Build/verify a same-filename MO2 overlay; never rewrite original mod plugins."""
from __future__ import annotations
import argparse
import collections
import datetime
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path
from audit import OUT, MO, MOD, CN, FIELDS, EXTRA, compatible, read_ui, ui_pairs, save

VERSION = '1.0.0'
H = struct.Struct('<4sIIIIHH')

def sha(data):
    return hashlib.sha256(data).hexdigest()

def parts(payload):
    pos = 0
    occurrence = collections.Counter()
    while pos < len(payload):
        start = pos
        sig, size = struct.unpack_from('<4sH', payload, pos)
        pos += 6
        if sig == b'XXXX':
            assert size == 4
            size = struct.unpack_from('<I', payload, pos)[0]
            pos += 4
            sig, short = struct.unpack_from('<4sH', payload, pos)
            assert short == 0
            pos += 6
        assert pos + size <= len(payload)
        n = occurrence[sig]
        occurrence[sig] += 1
        yield sig, n, payload[pos:pos + size], payload[start:pos + size]
        pos += size
    assert pos == len(payload)

def encode_sub(sig, raw):
    if len(raw) > 65535:
        return struct.pack('<4sHI4sH', b'XXXX', 4, len(raw), sig, 0) + raw
    return struct.pack('<4sH', sig, len(raw)) + raw

def rewrite(data, changes):
    used = set()
    def walk(start, end):
        out = []
        pos = start
        while pos < end:
            assert pos + 24 <= end
            sig, size = struct.unpack_from('<4sI', data, pos)
            if sig == b'GRUP':
                assert size >= 24 and pos + size <= end
                body = walk(pos + 24, pos + size)
                if body == data[pos + 24:pos + size]:
                    out.append(data[pos:pos + size])
                else:
                    head = bytearray(data[pos:pos + 24])
                    struct.pack_into('<I', head, 4, len(body) + 24)
                    out.append(bytes(head) + body)
                pos += size
                continue
            assert pos + 24 + size <= end
            head = bytearray(data[pos:pos + 24])
            flags, form = struct.unpack_from('<II', head, 8)
            relevant = {k: v for k, v in changes.items() if k[0] == form and k[1] == sig}
            if not relevant:
                out.append(data[pos:pos + 24 + size])
            else:
                assert sig != b'TES4'
                payload = data[pos + 24:pos + 24 + size]
                if flags & 0x40000:
                    expected = struct.unpack_from('<I', payload)[0]
                    payload = zlib.decompress(payload[4:])
                    assert len(payload) == expected
                patched = []
                for sub, n, raw, block in parts(payload):
                    key = form, sig, sub, n
                    if key in relevant:
                        assert sub in FIELDS | EXTRA.get(sig, set())
                        change = relevant[key]
                        assert raw == change['source'].encode('utf-8') + b'\0', key
                        assert compatible(change['source'], change['target']), key
                        patched.append(encode_sub(sub, change['target'].encode('utf-8') + b'\0'))
                        assert key not in used
                        used.add(key)
                    else:
                        patched.append(block)
                body = b''.join(patched)
                if flags & 0x40000:
                    body = struct.pack('<I', len(body)) + zlib.compress(body)
                struct.pack_into('<I', head, 4, len(body))
                out.append(bytes(head) + body)
            pos += 24 + size
        assert pos == end
        return b''.join(out)
    result = walk(0, len(data))
    assert used == changes.keys(), ('unapplied edits', changes.keys() - used)
    verify(data, result, changes)
    return result

def verify(original, translated, changes):
    """Every header, record, subrecord, reference and non-text byte must match."""
    def flatten(data, start=0, end=None):
        end = len(data) if end is None else end
        pos = start
        while pos < end:
            head = data[pos:pos + 24]
            sig, size = struct.unpack_from('<4sI', head)
            if sig == b'GRUP':
                assert size >= 24
                yield 'group', head[:4] + head[8:]
                yield from flatten(data, pos + 24, pos + size)
                pos += size
            else:
                flags, form = struct.unpack_from('<II', head, 8)
                raw = data[pos + 24:pos + 24 + size]
                if flags & 0x40000:
                    expected = struct.unpack_from('<I', raw)[0]
                    raw = zlib.decompress(raw[4:])
                    assert len(raw) == expected
                yield 'record', (head[:4] + head[8:], sig, form, list(parts(raw)))
                pos += 24 + size
        assert pos == end
    a, b = list(flatten(original)), list(flatten(translated))
    assert len(a) == len(b)
    seen = set()
    for (kind, before), (kind2, after) in zip(a, b):
        assert kind == kind2
        if kind == 'group':
            assert before == after
            continue
        h1, sig, form, p1 = before
        h2, sig2, form2, p2 = after
        assert (h1, sig, form) == (h2, sig2, form2)
        assert len(p1) == len(p2)
        for (sub, n, raw1, block1), (sub2, n2, raw2, block2) in zip(p1, p2):
            assert (sub, n) == (sub2, n2)
            key = form, sig, sub, n
            if key in changes:
                assert raw1 == changes[key]['source'].encode('utf-8') + b'\0'
                assert raw2 == changes[key]['target'].encode('utf-8') + b'\0'
                seen.add(key)
            else:
                assert block1 == block2, (sig, form, sub)
    assert seen == changes.keys()

def main(install=False):
    audit = json.loads((OUT / 'audit.json').read_text(encoding='utf-8'))
    plan = json.loads((OUT / 'plan.json').read_text(encoding='utf-8'))
    stage = OUT / 'packages' / sha((OUT / 'plan.json').read_bytes())[:12]
    stage.mkdir(parents=True, exist_ok=True)
    assert not any(stage.iterdir()), 'Use a fresh staging directory to avoid stale overlays'
    grouped = collections.defaultdict(dict)
    for row in plan['plugins']:
        assert not audit['plugins'][row['plugin']]['localized']
        key = int(row['form'], 16), row['sig'].encode(), row['field'].encode(), row['occurrence']
        assert key not in grouped[row['plugin']]
        grouped[row['plugin']][key] = row
    manifest = dict(version=VERSION, source_profile=audit['profile'], plugins=[], ui=[])
    for name, changes in grouped.items():
        meta = audit['plugins'][name]
        source = Path(meta['path']).read_bytes()
        assert sha(source) == meta['sha256'], f'Source changed since audit: {name}'
        result = rewrite(source, changes)
        (stage / name).write_bytes(result)
        manifest['plugins'].append(dict(name=name, source=meta['path'], original_sha256=sha(source),
                                         translated_sha256=sha(result), text_fields=len(changes)))
    ui_groups = collections.defaultdict(dict)
    for row in plan['ui']:
        assert compatible(row['source'], row['target'])
        ui_groups[row['path']][row['key']] = row
    for relative, changes in ui_groups.items():
        first = next(iter(changes.values()))
        original, encoding = read_ui(Path(first['source_path']))
        old = ui_pairs(original)
        translated = []
        seen = set()
        for line in original.splitlines(keepends=True):
            ending = '\r\n' if line.endswith('\r\n') else '\n' if line.endswith('\n') else ''
            key = line.split('\t', 1)[0]
            if key in changes:
                assert old[key] == changes[key]['source']
                translated.append(key + '\t' + changes[key]['target'] + ending)
                seen.add(key)
            else:
                translated.append(line)
        assert seen == changes.keys()
        text = ''.join(translated)
        new = ui_pairs(text)
        assert old.keys() == new.keys()
        for key, value in old.items():
            assert new[key] == (changes[key]['target'] if key in changes else value)
        target = stage / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        # Skyrim/SkyUI translations use UTF-16 LE with BOM.
        target.write_bytes(text.encode('utf-16'))
        manifest['ui'].append(dict(path=relative, source=first['source_path'], text_fields=len(changes),
                                  original_sha256=sha(Path(first['source_path']).read_bytes()),
                                  translated_sha256=sha(target.read_bytes())))
    (stage / 'meta.ini').write_text('[General]\ngameName=Skyrim Special Edition\nmodid=0\nversion=' + VERSION + '\ncomments=独立汉化覆盖；仅修改可见文本；原模组保持不变。\n', encoding='utf-8')
    save('manifest.json', manifest)
    if install:
        # Check before installing rather than interrupting a running game/MO2 session.
        running = subprocess.run(['powershell', '-NoProfile', '-Command',
                                  'Get-Process SkyrimSE,skse64_loader,ModOrganizer -ErrorAction SilentlyContinue | Select-Object -ExpandProperty ProcessName'], capture_output=True).stdout
        assert not running.strip(), 'Close Skyrim/SKSE/MO2 before installation'
        destination = MO / 'mods' / MOD
        assert destination.resolve().parent == (MO / 'mods').resolve()
        assert not destination.exists(), 'Existing overlay requires explicit upgrade handling'
        profile = Path(audit['profile'])
        stamp = datetime.datetime.now(datetime.timezone(datetime.timedelta(hours=8))).strftime('%Y%m%d-%H%M%S')
        backup = MO / 'chs-patcher-backups' / stamp
        backup.mkdir(parents=True)
        profile_data = (profile / 'modlist.txt').read_bytes()
        for filename in ('modlist.txt', 'plugins.txt', 'loadorder.txt'):
            shutil.copy2(profile / filename, backup / filename)
        # Recheck every source immediately before making the overlay active.
        for row in manifest['plugins']:
            assert sha(Path(row['source']).read_bytes()) == row['original_sha256']
        for row in manifest['ui']:
            assert sha(Path(row['source']).read_bytes()) == row['original_sha256']
        shutil.copytree(stage, destination)
        shutil.copy2(OUT / 'manifest.json', backup / 'manifest.json')
        shutil.copy2(OUT / 'plan.json', backup / 'plan.json')
        decoded = profile_data.decode('utf-8-sig')
        assert not any(s[1:] == MOD for s in decoded.splitlines() if s[:1] in '+-')
        active = ('+' + MOD + '\r\n' + decoded).encode('utf-8')
        temp = profile / 'modlist.chs-patcher.tmp'
        temp.write_bytes(active)
        os.replace(temp, profile / 'modlist.txt')
        assert (profile / 'plugins.txt').read_bytes() == (backup / 'plugins.txt').read_bytes()
        assert (profile / 'loadorder.txt').read_bytes() == (backup / 'loadorder.txt').read_bytes()
        for row in manifest['plugins']:
            assert sha((destination / row['name']).read_bytes()) == row['translated_sha256']
        save('installed.json', dict(version=VERSION, destination=str(destination), backup=str(backup)))
    print(json.dumps(dict(plugins=len(manifest['plugins']), plugin_fields=sum(r['text_fields'] for r in manifest['plugins']),
                         ui_files=len(manifest['ui']), ui_fields=sum(r['text_fields'] for r in manifest['ui']),
                         installed=install), ensure_ascii=False, indent=2))

if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    parser = argparse.ArgumentParser()
    parser.add_argument('--install', action='store_true')
    main(parser.parse_args().install)
