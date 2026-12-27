"""Build a two-reference compatibility patch without editing installed plugins."""
from pathlib import Path
import hashlib
import json
import struct
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
sys.path.insert(0, str(REPO / "tools/weapon-balancer"))
import esp

GAME = Path("C:/Users/linos/Desktop/games/+skyrim")
SOURCE_NAME = "Blubbo_Trees_Variations_Nexus_noVanillaTrees.esp"
PATCH_NAME = "CanticleBarkBlubboPatch.esp"
VERSION = "0.1.0"
TARGETS = {0x02004ABE, 0x02004D3B}
U32 = lambda value: struct.pack("<I", value)


def sub(sig, value):
    return struct.pack("<4sH", sig, len(value)) + value


def record(sig, form, flags, version, payload):
    return esp.HEADER.pack(sig, len(payload), flags, form, 0, version, 0) + payload


def group(header, body):
    # Keep the source plugin's world/cell/subgroup labels and nesting verbatim.
    return header[:4] + U32(len(body) + 24) + header[8:] + body


def select_references(data, replacements):
    found = set()

    def walk(start, end):
        result = bytearray()
        pos = start
        while pos + 24 <= end:
            sig = data[pos:pos + 4]
            length = struct.unpack_from("<I", data, pos + 4)[0]
            if sig == b"GRUP":
                if length < 24 or pos + length > end:
                    raise ValueError("Invalid source group")
                children = walk(pos + 24, pos + length)
                if children:
                    result.extend(group(data[pos:pos + 24], children))
                pos += length
            else:
                form = struct.unpack_from("<I", data, pos + 12)[0]
                if sig == b"REFR" and form in replacements:
                    result.extend(replacements[form])
                    found.add(form)
                pos += 24 + length
        return bytes(result)

    result = walk(0, len(data))
    if found != TARGETS:
        raise ValueError("Target reference group not found")
    return result


def build():
    sources = list((GAME / "MO2/mods").glob("*/" + SOURCE_NAME))
    if len(sources) != 1:
        raise ValueError("Expected one Blubbo plugin")
    source = sources[0]
    header = esp.read_header(source)
    masters = header["masters"] + [SOURCE_NAME]
    expected = ["skyrim.esm", "update.esm", "dawnguard.esm", "hearthfires.esm", "dragonborn.esm"]
    if [name.lower() for name in header["masters"]] != expected or header["localized"]:
        raise ValueError("Source master order or localization differs; rebuild mapping first")
    original = source.read_bytes()
    rows = {form: (sig, flags, version, payload) for sig, form, flags, version, payload in
            esp.iter_records(original, {b'TREE', b'REFR', b'WRLD', b'CELL'})}
    ref_rows = {form: rows[form] for form in TARGETS}
    base_ids = {struct.unpack("<I", esp.sub_map(row[3])[b'NAME'])[0] for row in ref_rows.values()}
    if base_ids != {0x05065DC7}:
        raise ValueError("Unexpected Blubbo replacement tree")
    tree_sig, tree_flags, tree_version, tree_payload = rows[0x05065DC7]
    if tree_sig != b'TREE' or b'PFIG' in esp.sub_map(tree_payload) or b'VMAD' in esp.sub_map(tree_payload):
        raise ValueError("Source tree no longer matches the diagnosed defect")

    vanilla = GAME / "SkyrimSE/Data/Dawnguard.esm"
    vanilla_tree = next(payload for sig, form, flags, version, payload in
                        esp.iter_records(vanilla.read_bytes(), {b'TREE'}) if form == 0x0200B4EC)
    vanilla_parts = esp.sub_map(vanilla_tree)
    if vanilla_parts[b'PFIG'] != U32(0x0201932B):
        raise ValueError("Unexpected vanilla bark item")
    clone = (len(masters) << 24) | 0x800
    clone_payload = b''.join(sub(sig, value) for sig, value in esp.iter_subrecords(tree_payload)
                             if sig not in {b'EDID', b'FULL', b'PFIG', b'SNAM'})
    clone_payload = sub(b'EDID', b'CBDHarvestableBlubboAncestorTree\0') + clone_payload
    clone_payload += sub(b'FULL', '颂歌之树树皮\0'.encode('utf-8'))
    clone_payload += sub(b'PFIG', vanilla_parts[b'PFIG']) + sub(b'SNAM', vanilla_parts[b'SNAM'])
    tree_record = record(b'TREE', clone, tree_flags, tree_version, clone_payload)
    replacements = {}
    for form, (sig, flags, version, payload) in ref_rows.items():
        patched = b''.join(sub(key, U32(clone) if key == b'NAME' else value)
                           for key, value in esp.iter_subrecords(payload))
        replacements[form] = record(sig, form, flags, version, patched)
    refs = select_references(original, replacements)
    tes4_payload = sub(b'HEDR', struct.pack('<fII', 1.7, 3, 0x801))
    tes4_payload += sub(b'CNAM', b'Local Skyrim compatibility patch\0')
    tes4_payload += sub(b'SNAM', b'Restore bark harvesting on two Blubbo ancestor trees.\0')
    for name in masters:
        tes4_payload += sub(b'MAST', name.encode('utf-8') + b'\0') + sub(b'DATA', b'\0' * 8)
    encoded = record(b'TES4', 0, 0x200, 44, tes4_payload)
    encoded += group(b'GRUP' + b'\0' * 4 + b'TREE' + b'\0' * 12, tree_record) + refs

    # Validate the actual encoded records, not just construction inputs.
    out_rows = list(esp.iter_records(encoded))
    assert len(out_rows) == 4
    out_refs = {form: payload for sig, form, flags, version, payload in out_rows if sig == b'REFR'}
    assert set(out_refs) == TARGETS
    for form, payload in out_refs.items():
        before = list(esp.iter_subrecords(ref_rows[form][3]))
        after = list(esp.iter_subrecords(payload))
        assert len(before) == len(after)
        for (key, value), (other, patched) in zip(before, after):
            assert key == other
            assert patched == (U32(clone) if key == b'NAME' else value)
    clone_parts = esp.sub_map(clone_payload)
    assert clone_parts[b'MODL'] == esp.sub_map(tree_payload)[b'MODL']
    assert clone_parts[b'PFIG'] == vanilla_parts[b'PFIG']
    assert clone_parts[b'CNAM'] == esp.sub_map(tree_payload)[b'CNAM']
    release = ROOT / 'build/release'
    release.mkdir(parents=True, exist_ok=True)
    plugin = release / PATCH_NAME
    plugin.write_bytes(encoded)
    assert esp.read_header(plugin)['masters'] == masters
    package = ROOT / f'packaging/CanticleBarkBlubboPatch-{VERSION}.zip'
    package.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(package, 'w', zipfile.ZIP_DEFLATED) as archive:
        archive.write(plugin, PATCH_NAME)
        archive.write(ROOT / 'README.md', 'README.md')
    with zipfile.ZipFile(package) as archive:
        assert archive.testzip() is None and archive.read(PATCH_NAME) == encoded
    manifest = {'version': VERSION, 'plugin': PATCH_NAME, 'source_sha256': hashlib.sha256(original).hexdigest(),
                'sha256': hashlib.sha256(encoded).hexdigest(), 'references': [f'{f:08X}' for f in sorted(TARGETS)],
                'master_count': len(masters), 'new_records': 1, 'overrides': 2}
    (ROOT / 'build/manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    print(json.dumps(manifest, indent=2))
    print(package)


if __name__ == '__main__':
    build()
