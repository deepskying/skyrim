"""Build stable ESL potion slots; the workshop restores their spell effects per save."""
import struct
from paths import GAME, ROOT
from plugin_records import records, subrecords, edid, sub, encode, group


def build():
    template = next(r for r in records(GAME / 'Data/Skyrim.esm', {b'ALCH'}) if edid(r) == 'Waterbreathing04')
    retained = [(k, v) for k, v in subrecords(template['data'])
                if k in {b'OBND', b'KSIZ', b'KWDA', b'MODL', b'YNAM', b'ZNAM', b'DATA', b'ENIT'}]
    slots = []
    for index in range(128):
        payload = sub(b'EDID', f'MBSlot{index:03}'.encode() + b'\0')
        payload += sub(b'FULL', '魔法瓶〔绑定待恢复〕'.encode() + b'\0')
        for key, value in retained:
            if key == b'ENIT':
                value = struct.pack('<II', 0, 0x10001) + value[8:]
            payload += sub(key, value)
        # Unbound slots have no effect and cannot grant a free placeholder buff.
        slots.append(dict(sig=b'ALCH', form=0x01000800 + index, data=payload))
    # Stable effect proxies turn concentration buffs into timed potion effects.
    effect_template = next(r for r in records(GAME / 'Data/Skyrim.esm', {b'MGEF'}) if edid(r) == 'AlchRestoreHealth')
    effect_parts = [(k, v) for k, v in subrecords(effect_template['data'])
                    if k in {b'MDOB', b'KSIZ', b'KWDA', b'DATA', b'SNDD'}]
    proxies = []
    for index in range(128 * 8):
        payload = sub(b'EDID', f'MBTimedEffect{index:04}'.encode() + b'\0')
        payload += sub(b'FULL', '魔法瓶定时效果'.encode() + b'\0')
        payload += b''.join(sub(k, v) for k, v in effect_parts)
        payload += sub(b'DNAM', b'\0')
        proxies.append(dict(sig=b'MGEF', form=0x01000900 + index, data=payload))
    header = sub(b'HEDR', struct.pack('<fII', 1.7, len(slots) + len(proxies) + 2, 0xD00))
    header += sub(b'CNAM', b'linos\0') + sub(b'MAST', b'Skyrim.esm\0') + sub(b'DATA', bytes(8))
    output = ROOT / 'bottles/data/MagicBottles.esp'
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(encode(dict(sig=b'TES4', flags=0x200, form=0, data=header)) + group(b'MGEF', proxies) + group(b'ALCH', slots))
    actual = list(records(output))
    assert len(actual) == 1153 and len({r['form'] for r in actual}) == 1153
    assert all(0x01000800 <= r['form'] < 0x01000D00 for r in actual[1:])
    assert len([r for r in actual if r['sig'] == b'MGEF']) == 1024
    assert all(not any(k == b'EFID' for k, _ in subrecords(r['data'])) for r in actual[1:])
    print(output)


if __name__ == '__main__':
    build()
