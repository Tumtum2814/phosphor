#!/usr/bin/env python3
"""Behavioral tests for TamaPoke-inspired starter and typed habitat catalog."""
import json
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from generate_pet_assets import generate
VALID_TYPES = {
    'normal', 'fire', 'water', 'electric', 'grass', 'ice', 'fighting',
    'poison', 'ground', 'flying', 'psychic', 'bug', 'rock', 'ghost',
    'dragon', 'dark', 'steel', 'fairy'
}
STARTERS = {1, 4, 25, 92, 63, 74, 66, 16}


class PetCatalogTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.catalog = json.loads((ROOT / 'design/plugins/species.json').read_text())
        additions = json.loads((ROOT / 'design/plugins/assets/starter-additions.json').read_text())
        cls.catalog.update({k: {key: value for key, value in item.items()
                                if key not in ('binary', 'credits')}
                            for k, item in additions.items()})
        cls.by_id = {int(k): v for k, v in cls.catalog.items()}

    def test_every_species_declares_canonical_primary_and_optional_secondary_type(self):
        for dex, species in self.by_id.items():
            with self.subTest(dex=dex):
                self.assertIn('types', species)
                self.assertIn(len(species['types']), (1, 2))
                self.assertEqual(len(species['types']), len(set(species['types'])))
                self.assertTrue(set(species['types']) <= VALID_TYPES)

    def test_explicit_starter_choices_and_evolution_lines_exist(self):
        self.assertTrue(STARTERS <= self.by_id.keys())
        for base, next_id in ((63, 64), (64, 65), (66, 67), (67, 68), (74, 75), (75, 76)):
            with self.subTest(base=base):
                self.assertEqual(self.by_id[base]['evolution']['to'], next_id)
                self.assertEqual(self.by_id[next_id]['family'], self.by_id[base]['family'])

    def test_firmware_catalog_emits_all_eleven_families_with_types(self):
        outputs, _, _, _ = generate()
        header = outputs[ROOT / 'firmware/src/boards/touch349/gadget/PetCatalog.h'].decode()
        self.assertIn('FAMILY_IDS[11]', header)
        self.assertIn('SPECIES[32]', header)
        self.assertIn('PokemonType::Psychic', header)
        self.assertIn('PokemonType::Ground', header)

    def test_added_species_use_pinned_tamapoke_binary_and_per_species_spritecollab_credit(self):
        additions = json.loads((ROOT / 'design/plugins/assets/starter-additions.json').read_text())
        self.assertEqual(set(additions), {'63', '64', '65', '66', '67', '68', '74', '75', '76'})
        for dex, item in additions.items():
            with self.subTest(dex=dex):
                species = self.by_id[int(dex)]
                self.assertEqual(species['name'], item['name'])
                self.assertTrue((ROOT / 'design/plugins' / item['binary']['path']).is_file())
                self.assertEqual(item['binary']['verified_against_pinned_source'], True)
                credit = ROOT / 'design/plugins' / item['credits']['path']
                self.assertTrue(credit.is_file())
                self.assertIn('PMDCollab/SpriteCollab', item['credits']['url'])
                self.assertEqual(item['credits']['verified_against_pinned_source'], True)


if __name__ == '__main__':
    unittest.main()
