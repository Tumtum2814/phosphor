"""Check integration points for the standalone Pokémon page and device rotation."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GADGET = ROOT / 'firmware/src/boards/touch349/gadget'


class DeviceSettingsTest(unittest.TestCase):
    def test_pokemon_page_is_toggleable_in_both_settings_surfaces(self):
        gadget = (GADGET / 'Gadget.cpp').read_text()
        web = (GADGET / 'SettingsPage.cpp').read_text()
        self.assertRegex(gadget, r'Mode::Pokemon, "pokemon", "POKEMON", "POKEMON", true')
        self.assertNotIn('Apps_RegisterPlugin(&APP_POKEMON', gadget)
        self.assertRegex(web, r"\['pokemon', 'Pokémon', 'Pokémon'\]")
        self.assertIn('case Mode::Pokemon: APP_POKEMON.draw(now);', gadget)

    def test_rotation_uses_persistent_setting_from_device_ui(self):
        ui = (GADGET / 'SettingsUi.cpp').read_text()
        self.assertIn('"ROTATION"', ui)
        self.assertRegex(ui, re.escape('case ROTATION: apply(settings::rotate180() ? "rotate180=0\\n" : "rotate180=1\\n");'))
        self.assertIn('L("UPSIDE DOWN", "TERS")', ui)


if __name__ == '__main__':
    unittest.main()
