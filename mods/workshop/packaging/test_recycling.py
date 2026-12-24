import json
import unittest
from package import OUT, PANEL_POWER, ROOT

class NativeRecyclingTests(unittest.TestCase):
    def test_equipment_uses_only_exchange(self):
        plugins = ROOT / 'data/SKSE/Plugins'
        rules = json.loads((plugins / 'EquipmentWorkshop.recycling.rules.json').read_text())
        self.assertFalse(any(r.get('formType') in (26, 41) for r in rules['rules']))
        self.assertTrue(any(r.get('formType') == 42 for r in rules['rules']))
        settings = json.loads((plugins / 'EquipmentWorkshop.exchange.json').read_text())
        self.assertEqual([settings[k] for k in ('left','right','submit')], [51,52,184])
        self.assertTrue(settings['confirmSpecial'])
        self.assertEqual(settings['position'], 'row')
        pool = json.loads((plugins / 'EquipmentWorkshop.exchange.rules.json').read_text())
        self.assertEqual(pool['weights'], dict(alchemy=73, metal=15, gem=7, soul=2, filledSoul=3))
        self.assertNotIn('include', pool)

    def test_rules_reference_only_native_masters(self):
        rules = json.loads((ROOT / 'data/SKSE/Plugins/EquipmentWorkshop.recycling.rules.json').read_text())
        self.assertEqual(rules['version'], 1)
        self.assertGreaterEqual(sum(len(g['items']) for g in rules['groups']), 70)
        for record in [r['output'] for r in rules['rules']] + [g['output'] for g in rules['groups']] + [i for g in rules['groups'] for i in g['items']]:
            self.assertIn(record['plugin'], ['Skyrim.esm', 'HearthFires.esm', 'Dragonborn.esm'])
            self.assertTrue(0 < record['id'] <= 0xFFFFFF)

    def test_package_has_no_old_recycling_runtime(self):
        self.assertTrue((OUT / 'SKSE/Plugins/EquipmentWorkshop.dll').is_file())
        for suffix in ('.json', '.rules.json'):
            self.assertTrue((OUT / ('SKSE/Plugins/EquipmentWorkshop.exchange' + suffix)).is_file())
        self.assertTrue((OUT / 'SKSE/Plugins/EquipmentWorkshop.recycling.rules.json').is_file())
        self.assertEqual({PANEL_POWER, 'MagicArrows.esp', 'MagicBottles.esp', 'The Blood of Divines.esp'},
                         {p.name for p in OUT.glob('*.esp')})
        self.assertFalse(list(OUT.rglob('zsr*')))
        self.assertFalse(list(OUT.rglob('SimpleRecycling*')))

if __name__ == '__main__': unittest.main()
