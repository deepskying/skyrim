"""Validate shipped binary links, saved alias binding and optional templates."""
from pathlib import Path
import json
import re
import encounters as book
import struct
import sys
import unittest
from plugin_records import records, subrecords, edid
from build import ROOT, REPO, GAME_ROOT, validate_config

class Reader:
    def __init__(self, data):
        self.data, self.pos = data, 0

    def unpack(self, fmt):
        result = struct.unpack_from(fmt, self.data, self.pos)
        self.pos += struct.calcsize(fmt)
        return result

    def string(self):
        size, = self.unpack('<H')
        value = self.data[self.pos:self.pos+size].decode('utf8')
        self.pos += size
        return value

    def script(self):
        name = self.string()
        status, count = self.unpack('<BH')
        props = {}
        for _ in range(count):
            prop = self.string()
            typ, flags, unused, alias, form = self.unpack('<BBHHI')
            if (typ, flags, unused, alias) != (1, 1, 0, 0xFFFF):
                raise ValueError('Unexpected property encoding')
            props[prop] = form
        return name, status, props

class PluginTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = list(records(ROOT / 'data/WildernessEncounters.esp'))
        cls.by_id = {row['form']: row for row in cls.rows}
        cls.by_name = {edid(row): row for row in cls.rows}
        cls.parts = {key: dict(subrecords(row['data'])) for key, row in cls.by_name.items()}

    def test_light_plugin_ids_dependencies_and_record_count(self):
        header = self.rows[0]
        self.assertEqual(header['flags'] & 0x200, 0x200)
        parts = list(subrecords(header['data']))
        self.assertEqual([v for k, v in parts if k == b'MAST'], [b'Skyrim.esm\0'])
        self.assertEqual(struct.unpack('<fII', dict(parts)[b'HEDR'])[1], len(self.rows)-1)
        ids = [r['form'] for r in self.rows[1:]]
        self.assertEqual(len(ids), len(set(ids)))
        self.assertTrue(all(0x01000800 <= value < 0x01001000 for value in ids))
        self.assertEqual(set(row['sig'] for row in self.rows[1:]), {b'QUST', b'FLST', b'FACT', b'MESG', b'SPEL', b'MGEF', b'SOUN'})

    def test_startup_quest_properties_and_load_game_alias(self):
        q = self.parts['WEControllerQuest']
        self.assertEqual(struct.unpack('<HBBII', q[b'DNAM'])[0], 0x11)
        self.assertEqual(q[b'ALFR'], struct.pack('<I', 0x14))
        reader = Reader(q[b'VMAD'])
        self.assertEqual(reader.unpack('<HHH'), (5, 2, 1))
        name, status, props = reader.script()
        self.assertEqual((name, status), ('WEController', 0))
        expected_types = {'Markers': b'FLST', 'Bandits': b'FLST', 'Wolves': b'FLST', 'Trolls': b'FLST',
                          'Beasts': b'FLST', 'Extras': b'FLST', 'Menu': b'MESG', 'Robbery': b'MESG',
                          'Directions': b'MESG', 'Warning': b'MESG', 'Help': b'MESG',
                          'SideA': b'FACT', 'SideB': b'FACT', 'SettingsPower': b'SPEL'}
        self.assertEqual(set(props), set(expected_types))
        for key, typ in expected_types.items():
            self.assertEqual(self.by_id[props[key]]['sig'], typ)
        self.assertEqual(reader.unpack('<BH'), (2, 0))
        self.assertEqual(reader.string(), '')
        self.assertEqual(reader.unpack('<H'), (1,))
        self.assertEqual(reader.unpack('<HHIHHH'), (0, 0, 0x01000800, 5, 2, 1))
        self.assertEqual(reader.script(), ('WELoadAlias', 0, {}))
        self.assertEqual(reader.pos, len(reader.data))
        self.assertEqual((ROOT / 'data/SEQ/WildernessEncounters.seq').read_bytes(), struct.pack('<I', 0x01000800))

    def test_all_vanilla_pool_and_marker_links_exist(self):
        master = {r['form']: r for r in records(GAME_ROOT / 'SkyrimSE/Data/Skyrim.esm',
                                               {b'CELL', b'WRLD', b'REFR', b'NPC_', b'LVLN'})}
        self.assertEqual(edid(master[0x73FC2]), 'LCharHunter')
        self.assertEqual(master[0x73FC2]['sig'], b'LVLN')
        trolls = [edid(master[struct.unpack('<I', v)[0]]) for k, v in
                  subrecords(self.by_name['WETrollPool']['data']) if k == b'LNAM']
        self.assertEqual(trolls, ['EncTroll', 'EncTrollFrost'])
        for name in ('WESpawnMarkers', 'WEBanditPool', 'WEWolfPool', 'WETrollPool', 'WEBeastPool'):
            forms = [struct.unpack('<I', value)[0] for key, value in subrecords(self.by_name[name]['data']) if key == b'LNAM']
            self.assertTrue(forms)
            self.assertEqual(len(forms), len(set(forms)))
            for form in forms:
                self.assertIn(form, master)
                if name == 'WESpawnMarkers':
                    row = master[form]
                    self.assertEqual(row['sig'], b'REFR')
                    self.assertTrue(row['flags'] & 0x400) # persistent marker
                    self.assertIn(dict(subrecords(row['data']))[b'XLRT'], (struct.pack('<I', 0x4A5FE), struct.pack('<I', 0x4A5F5)))
                else:
                    self.assertIn(master[form]['sig'], (b'NPC_', b'LVLN'))

    def test_readable_choice_boxes_and_setting_spell_script(self):
        for name, buttons in (('WESettingsMenu', 9), ('WEDifficulty', 4), ('WERobbery', 3), ('WEDirections', 2), ('WEWarning', 2), ('WEHelp', 2)):
            row = self.by_name[name]
            parts = list(subrecords(row['data']))
            self.assertEqual(dict(parts)[b'DNAM'], struct.pack('<I', 1)) # waits for input
            self.assertEqual(len([v for k, v in parts if k == b'ITXT']), buttons)
            text = dict(parts)[b'DESC'].decode('utf8').rstrip('\0')
            self.assertTrue(text)
            self.assertNotIn('\ufffd', text)
        spell = self.parts['WESettingsPower']
        effect_id = struct.unpack('<I', spell[b'EFID'])[0]
        self.assertEqual(self.by_id[effect_id]['sig'], b'MGEF')
        effect = Reader(dict(subrecords(self.by_id[effect_id]['data']))[b'VMAD'])
        self.assertEqual(effect.unpack('<HHH'), (5, 2, 1))
        self.assertEqual(effect.script(), ('WESettingsEffect', 0, {}))
        for name in ('WESense', 'WEBook', 'WEPools', 'WEController', 'WELoadAlias', 'WESettingsEffect'):
            self.assertEqual((ROOT / f'data/Scripts/{name}.pex').read_bytes()[:4], bytes.fromhex('fa57c0de'))
        self.assertIn('强盗头目'.encode('utf8'), (ROOT / 'data/Scripts/WEController.pex').read_bytes())

    def test_conflict_sides_are_mutual_enemies(self):
        for side, other in ((0, 1), (1, 0)):
            parts = list(subrecords(self.by_name['WEEncounterSide' + str(side)]['data']))
            self.assertEqual([key for key, _ in parts], [b'EDID', b'XNAM', b'XNAM', b'DATA'])
            self.assertEqual([struct.unpack('<IiI', v) for k, v in parts if k == b'XNAM'],
                             [(0x01000830+side, 0, 2), (0x01000830+other, 0, 1)])

    def test_optional_templates_in_current_install_are_nonunique_combatants(self):
        sys.path.insert(0, str(REPO / 'tools/weapon-balancer'))
        import scan
        import esp
        mo2 = GAME_ROOT / 'MO2'
        if not mo2.exists():
            self.skipTest('MO2 is not present')
        paths = scan.profile_paths(mo2, None)
        index = scan.plugin_index(paths['mods_dir'], GAME_ROOT / 'SkyrimSE/Data', scan.mod_priority(paths['modlist']))
        config = json.loads((ROOT / 'source/pools.json').read_text(encoding='utf8'))
        cache = {}
        for entry in validate_config(config):
            path = index.get(entry['plugin'].lower())
            if path is None:
                continue
            if path not in cache:
                masters = esp.read_header(path)['masters']
                cache[path] = {row['form'] & 0xFFFFFF: row for row in records(path, {b'NPC_'}) if row['form'] >> 24 == len(masters)}
            for value in entry['forms']:
                with self.subTest(group=entry['key'], form=value):
                    row = cache[path][int(value, 0)]
                    props = dict(subrecords(row['data']))
                    flags = struct.unpack_from('<I', props[b'ACBS'])[0]
                    self.assertEqual(flags & (0x2 | 0x20 | 0x800 | 0x20000000 | 0x80000000), 0)
                    self.assertEqual(row['flags'] & 0x20, 0) # deleted record
                    self.assertFalse(any(word in edid(row).lower() for word in ('audio', 'sound', 'voice', 'pet')))
                    self.assertNotIn(b'VMAD', props) # custom scripts need separate review
                    position = entry['forms'].index(value)
                    self.assertEqual(edid(row), entry['editor_ids'][position])
                    if int(entry['id'], 0) > 0x908:
                        level = struct.unpack_from('<H', props[b'ACBS'], 10)[0] if flags & 128 else struct.unpack_from('<h', props[b'ACBS'], 8)[0]
                        self.assertGreaterEqual(entry['min_level'], min(level, 80))

    def test_pool_ids_preserve_previous_save_bindings(self):
        config = json.loads((ROOT / 'source/pools.json').read_text(encoding='utf8'))
        original = ('cyrodiil_wolves', 'ogres', 'ettins', 'goblins', 'mountain_lions',
                    'snow_leopards', 'monster_wolves', 'monster_trolls', 'monster_spiders')
        by_key = {entry['key']: entry for entry in config['groups']}
        for index, key in enumerate(original):
            self.assertEqual(int(by_key[key]['id'], 0), 0x900 + index)
        for entry in config['groups']:
            row = self.by_id[0x01000000 | int(entry['id'], 0)]
            self.assertEqual(row['sig'], b'FLST')
            self.assertEqual(edid(row), 'WEExtra_' + entry['key'])
        menu = self.parts['WESettingsMenu'][b'DESC'].decode('utf8')
        self.assertIn(config['version'], menu)
        self.assertIn(str(len(config['groups'])), menu)

    def test_catalog_coverage_and_scene_budgets(self):
        self.assertEqual(len(book.EVENTS), 65)
        self.assertEqual(len(book.CATEGORIES), 12)
        self.assertEqual(sum(n for _,n in book.CATEGORIES), 100)
        self.assertEqual(sorted(sum(book.GROUPS, [])), list(range(65)))
        self.assertEqual(len({row[0] for row in book.EVENTS}), 65)
        for i, (_,level,cond,mode,a,b,waves,hint) in enumerate(book.EVENTS):
            with self.subTest(scene=i):
                self.assertIn(cond, book.CONDITIONS)
                self.assertIn(mode, book.MODES)
                self.assertGreaterEqual(int(level), 1)
                self.assertEqual(i < 6, mode == 'legacy')
                if i < 6:
                    continue
                self.assertNotEqual(a, '-')
                self.assertEqual(b != '-', mode == 'battle' or int(waves) > 0)
                # Two reserved slots cover the optional follower and story bosses.
                actors = len(a) + len(b.strip('-')) * max(1, int(waves))
                self.assertLessEqual(actors + 2, 20)
                self.assertIn(hint.encode('utf8'), (ROOT/'data/Scripts/WEBook.pex').read_bytes())

    def test_dialogue_and_module_pages(self):
        for i, action in book.BUTTONS.items():
            parts = list(subrecords(self.by_id[0x01000A00 + i]['data']))
            self.assertEqual([v[:-1].decode('utf8') for k,v in parts if k == b'ITXT'], [action, '离开'])
            self.assertEqual(dict(parts)[b'DESC'][:-1].decode('utf8'), book.EVENTS[i][-1])
        for i in range(2):
            parts = list(subrecords(self.by_id[0x01000A50+i]['data']))
            self.assertEqual(sum(k == b'ITXT' for k,_ in parts), 9)
            self.assertEqual(dict(parts)[b'DESC'].count(b'%.0f'), 6)

    def test_scene_cast_and_sound_links(self):
        found = set()
        for file in ('Skyrim.esm', 'Dawnguard.esm'):
            for row in records(GAME_ROOT/'SkyrimSE/Data'/file, {b'NPC_',b'LVLN',b'SNDR'}):
                name = edid(row)
                if name == 'NPCWolfHowlDistant':
                    self.assertEqual(self.parts['WEWolfHowl'][b'SDSC'], struct.pack('<I',row['form']))
                    found.add(name)
                if name not in book.CAST.values():
                    continue
                found.add(name)
                self.assertFalse(row['flags'] & 0x20)
                if row['sig']==b'NPC_':
                    parts = dict(subrecords(row['data']))
                    self.assertNotIn(b'VMAD',parts)
                    self.assertFalse(struct.unpack_from('<I',parts[b'ACBS'])[0] & 0xA0000822)
        self.assertEqual(found, set(book.CAST.values()) | {'NPCWolfHowlDistant'})

    def test_generated_selection_gates(self):
        src = (ROOT/'build/generated/WEBook.psc').read_text(encoding='utf-8-sig')
        self.assertEqual(sorted(map(int,re.findall(r'pick = (\d+)',src))),list(range(65)))
        for j, ids in enumerate(book.GROUPS):
            section = src.split(f'If !off[{j}]')[1].split('If localWeight > 0')[0]
            for i in ids:
                rule = section.split(f'If recent.Find({i})')[0].rsplit('If level >= ',1)[1].splitlines()[0]
                _,level,cond,mode,*_ = book.EVENTS[i]
                self.assertEqual(rule.split()[0], level)
                self.assertEqual('!mounted' in rule, i in (1,2,3,4) or mode in ('talk','duel','rescue'))
                if cond != '-':
                    self.assertIn(f'ok[{book.CONDITIONS.index(cond)}]', rule)

    def test_all_generated_wave_plans(self):
        # Decode the emitted Papyrus arrays including zero-initialized slots.
        src = (ROOT/'build/generated/WEBook.psc').read_text(encoding='utf-8-sig')
        plans = re.findall(r'If id == (\d+)\s+((?:p\[\d+\] = -?\d+\s+)+)', src)
        self.assertEqual([int(i) for i,_ in plans], list(range(6,65)))
        for value,code in plans:
            scene = int(value)
            fields = [0]*16
            for index, number in re.findall(r'p\[(\d+)\] = (-?\d+)', code):
                fields[int(index)] = int(number)
            mode,first,second,waves = fields[:4]
            self.assertEqual(book.MODES[mode], book.EVENTS[scene][3])
            self.assertEqual(first, len(book.EVENTS[scene][4]))
            self.assertEqual(second, len(book.EVENTS[scene][5].strip('-')))
            self.assertTrue(all(fields[4:4+first]+fields[10:10+second]))
            self.assertEqual(waves,int(book.EVENTS[scene][6]))
            for tier in range(5):
                n = first + (second if mode == 2 else 0)
                if scene in (11,64) or (tier >= 3 and (scene in (6,10) or mode == 8)):
                    n += 1
                amount = waves
                if mode == 8 and tier == 4:
                    amount = min(4, waves+1)
                if mode == 8 and tier == 0:
                    amount = max(1, waves-1)
                self.assertLessEqual(n + second*amount + 2, 20, (scene,tier))

    def test_elite_affixes_and_spell_links(self):
        pex = (ROOT/'data/Scripts/WEController.pex').read_bytes()
        for label in '狂暴 铁壁 嗜血 瞬影 雷霆 复生 统御 分裂 极寒 不屈'.split():
            self.assertIn(label.encode('utf8'), pex)
        self.assertEqual(self.parts['WEDifficulty'][b'DESC'].count(b'%.0f'), 5)
        spells = {r['form']:edid(r) for r in records(GAME_ROOT/'SkyrimSE/Data/Skyrim.esm',{b'SPEL'})}
        for form,key in [(0x2dd29,'LightningBolt'),(0x2b96c,'IceSpike'),(0x5ad5c,'Oakflesh')]:
            self.assertEqual(spells[form],key)

    def test_native_bridge(self):
        dll = (ROOT/'data/SKSE/Plugins/WildernessSense.dll').read_bytes()
        pe = struct.unpack_from('<I', dll, 60)[0]
        self.assertEqual(dll[pe:pe+6], b'PE\0\0\x64\x86')
        for symbol in (b'SKSEPlugin_Load', b'SKSEPlugin_Query', b'SKSEPlugin_Version'):
            self.assertIn(symbol + b'\0', dll)
        script = (ROOT/'data/Scripts/WESense.pex').read_bytes()
        for name in (b'Request', b'Poll', b'Assess', b'Track', b'Consume'):
            self.assertTrue(name in dll and name in script)
        self.assertIn(b'WildernessSense', (ROOT/'data/Scripts/WEController.pex').read_bytes())

    def test_configuration_rejects_invalid_names_and_ids(self):
        for entry in ({'key': 'a', 'plugin': 'x".esp', 'forms': ['0x800']},
                      {'key': 'a', 'plugin': 'x.esp', 'forms': ['0x01000800']},
                      {'key': 'a', 'plugin': 'x.esp', 'forms': ['0x800', '0x800']},
                      {'key': 'a', 'plugin': 'x.esp', 'forms': ['0x800'], 'min_level': 0},
                      {'key': 'a', 'plugin': 'x.esp', 'forms': ['0x800'], 'id': '0x800'}):
            with self.assertRaises(ValueError):
                validate_config({'groups': [entry]})

if __name__ == '__main__':
    unittest.main()
