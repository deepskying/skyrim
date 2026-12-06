"""Build stable ESL potion slots; the workshop restores their spell effects per save."""
import struct
from paths import GAME, ROOT
from plugin_records import records, subrecords, edid, sub, encode, group


def collection_particles(template):
    fields = dict(subrecords(template['data']))
    data = bytearray(fields[b'DATA'])
    assert len(data) == 400
    data[0] |= 1  # Legacy no-membrane flag.
    struct.pack_into('<I', data, 0x180, 0x401)  # No membrane; exclude weapons from emission.
    # Birth ramp, hold, fade, density, and no persistent emission after the pulse.
    struct.pack_into('<5f', data, 0x70, 0.15, 1.05, 0.15, 13.0, 0.0)
    # Lifetime and variance, slow outward motion, soft upward drift.
    struct.pack_into('<10f', data, 0x84, 1.4, 0.15, 8.0, 0.0, 0.0, 0.0, 17.0, 0.0, 0.0, 3.0)
    struct.pack_into('<4f', data, 0xAC, 1.7, 0.25, 0.2, 1.0)
    data[0xBC:0xC8] = bytes((104, 189, 77, 0, 183, 244, 111, 0, 94, 190, 83, 0))
    struct.pack_into('<6f', data, 0xC8, 0.03, 0.72, 0.0, 0.0, 0.25, 1.0)
    struct.pack_into('<f', data, 0xE0, 4.0)
    struct.pack_into('<I', data, 0x134, 0)  # No ambient sound.
    struct.pack_into('<2f', data, 0x15C, 3.0, 3.0)  # Start near the character surface.
    payload = sub(b'EDID', b'MBCollectionParticles\0') + sub(b'ICO2', fields[b'ICO2'])
    payload += sub(b'DATA', data)
    return dict(sig=b'EFSH', form=0x01000D02, data=payload)


def collection_recipe(game_records):
    effect, spell = 0x01000D00, 0x01000D01
    name = '采集'.encode() + b'\0'
    data = bytearray(152)
    shader = game_records['MagicArmorOakFleshFXS']['form']
    struct.pack_into('<I', data, 0, 0x1C02)  # Recover, No Magnitude, No Area, Persist FX
    for offset in (12, 16, 68, 88):
        struct.pack_into('<i', data, offset, -1)
    struct.pack_into('<I', data, 32, shader)
    struct.pack_into('<I', data, 64, 1)  # Script archetype, used as a timed native marker
    struct.pack_into('<I', data, 80, 1)  # Fire and Forget, Self
    description = '微光环绕身体，自动采集周围物品；敌人尸体仅在战斗结束后搜刮。'.encode() + b'\0'
    effect_data = sub(b'EDID', b'MBCollectionEffect\0') + sub(b'FULL', name)
    effect_data += sub(b'DATA', data) + sub(b'DNAM', description)
    spell_data = sub(b'EDID', b'MBCollectionRecipe\0') + sub(b'OBND', bytes(12))
    spell_data += sub(b'FULL', name) + sub(b'ETYP', struct.pack('<I', 0x13F44))
    spell_data += sub(b'DESC', description)
    spell_data += sub(b'SPIT', struct.pack('<IIIfIIffI', 40, 1, 0, 0.5, 1, 0, 0, 0, 0))
    spell_data += sub(b'EFID', struct.pack('<I', effect)) + sub(b'EFIT', struct.pack('<fII', 0, 0, 120))
    return (dict(sig=b'MGEF', form=effect, data=effect_data),
            dict(sig=b'SPEL', form=spell, data=spell_data))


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
    shaders = {edid(r): r for r in records(GAME / 'Data/Skyrim.esm', {b'EFSH'})}
    collection_effect, collection_spell = collection_recipe(shaders)
    particles = collection_particles(shaders['HealCircleFXS'])
    header = sub(b'HEDR', struct.pack('<fII', 1.7, len(slots) + len(proxies) + 7, 0xD03))
    header += sub(b'CNAM', b'linos\0') + sub(b'MAST', b'Skyrim.esm\0') + sub(b'DATA', bytes(8))
    output = ROOT / 'bottles/data/MagicBottles.esp'
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(encode(dict(sig=b'TES4', flags=0x200, form=0, data=header))
                       + group(b'MGEF', proxies + [collection_effect])
                       + group(b'SPEL', [collection_spell]) + group(b'ALCH', slots)
                       + group(b'EFSH', [particles]))
    actual = list(records(output))
    assert len(actual) == 1156 and len({r['form'] for r in actual}) == 1156
    assert all(0x01000800 <= r['form'] < 0x01000D03 for r in actual[1:])
    assert len([r for r in actual if r['sig'] == b'MGEF']) == 1025
    assert all(not any(k == b'EFID' for k, _ in subrecords(r['data'])) for r in actual if r['sig'] == b'ALCH')
    spell = next(r for r in actual if r['sig'] == b'SPEL')
    fields = dict(subrecords(spell['data']))
    assert struct.unpack('<I', fields[b'EFID'])[0] == collection_effect['form']
    assert struct.unpack('<fII', fields[b'EFIT']) == (0, 0, 120)
    effect = next(r for r in actual if r['form'] == collection_effect['form'])
    flags, = struct.unpack_from('<I', dict(subrecords(effect['data']))[b'DATA'])
    assert flags & 0x1000
    particle = next(r for r in actual if r['form'] == particles['form'])
    particle_fields = dict(subrecords(particle['data']))
    assert particle['sig'] == b'EFSH' and particle_fields[b'ICO2'].rstrip(b'\0')
    particle_flags, = struct.unpack_from('<I', particle_fields[b'DATA'], 0x180)
    assert particle_flags & 1 and not particle_flags & 8
    print(output)


if __name__ == '__main__':
    build()
