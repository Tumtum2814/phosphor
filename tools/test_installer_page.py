"""Safety contract for the experimental fork's public landing page.

Run with: python3 -m unittest discover -s tools -p 'test_installer_page.py' -v
Only the Python standard library is required.
"""
from html.parser import HTMLParser
from pathlib import Path
import unittest
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]
FORK = 'https://github.com/Tumtum2814/phosphor/tree/feat/plugin-system'
PROTOTYPE = 'https://github.com/Tumtum2814/phosphor/blob/feat/plugin-system/design/plugins/prototype.html'
UPSTREAM = 'https://melihkoray.github.io/phosphor/'
UNAVAILABLE = 'Installation unavailable — no approved firmware release'


class PageParser(HTMLParser):
    def __init__(self, source):
        super().__init__(convert_charrefs=True)
        self.elements = []
        self.text = []
        self.stack = []
        self.feed(source)
        self.close()

    def handle_starttag(self, tag, attrs):
        element = {'tag': tag, 'attrs': dict(attrs), 'text': []}
        self.elements.append(element)
        if tag not in {'area', 'base', 'br', 'col', 'embed', 'hr', 'img',
                       'input', 'link', 'meta', 'param', 'source', 'track', 'wbr'}:
            self.stack.append(element)

    def handle_startendtag(self, tag, attrs):
        self.handle_starttag(tag, attrs)
        self.handle_endtag(tag)

    def handle_endtag(self, tag):
        for i in range(len(self.stack) - 1, -1, -1):
            if self.stack[i]['tag'] == tag:
                del self.stack[i:]
                break

    def handle_data(self, data):
        if not any(e['tag'] in {'script', 'style'} for e in self.stack):
            self.text.append(data)
            for element in self.stack:
                element['text'].append(data)

    def select(self, tag):
        return [e for e in self.elements if e['tag'] == tag]


def text(element):
    return ' '.join(' '.join(element['text']).split())


class InstallerPageTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = (ROOT / 'docs/index.html').read_text(encoding='utf-8')
        cls.page = PageParser(cls.source)
        cls.copy = ' '.join(' '.join(cls.page.text).split())

    def link(self, url):
        matches = [e for e in self.page.select('a') if e['attrs'].get('href') == url]
        self.assertTrue(matches, f'Missing link: {url}')
        return matches[0]

    def test_fork_identity_and_truthful_status(self):
        self.assertIn('Tumtum2814 experimental fork', self.copy)
        self.assertIn('experimental', text(self.page.select('title')[0]).lower())
        self.assertIn('compiled-plugin infrastructure', self.copy)
        self.assertRegex(self.copy, r'Spotify, stocks and Pokémon.*browser prototypes')
        self.assertIn('not firmware plugins', self.copy)

    def test_source_links_point_to_fork_branch_not_local_prototypes(self):
        self.link(FORK)
        self.link(PROTOTYPE)
        for link in self.page.select('a'):
            href = link['attrs'].get('href', '')
            if 'design/plugins' in href:
                self.assertEqual(href, PROTOTYPE)

    def test_original_author_is_credited(self):
        self.assertEqual(text(self.link('https://melihkoray.com')), 'Melih Koray')
        self.link('https://github.com/melihkoray/phosphor')
        self.assertIn('Original Phosphor', self.copy)

    def test_upstream_installer_is_explicitly_external_and_not_fork(self):
        label = text(self.link(UPSTREAM)).lower()
        for disclosure in ('official', 'upstream', 'external'):
            self.assertIn(disclosure, label)
        self.assertIn('not a fork build', self.copy)
        self.assertIn('stable upstream', self.copy)

    def test_install_control_is_disabled_with_exact_status(self):
        buttons = [e for e in self.page.select('button') if text(e) == UNAVAILABLE]
        self.assertEqual(len(buttons), 1)
        attrs = buttons[0]['attrs']
        self.assertIn('disabled', attrs)
        self.assertEqual(attrs.get('type'), 'button')
        self.assertEqual(attrs.get('aria-disabled'), 'true')
        self.assertNotIn('onclick', attrs)

    def test_no_active_firmware_paths_or_installer_code(self):
        self.assertNotIn('esp-web-install-button', self.source.lower())
        self.assertNotIn('esp-web-tools', self.source.lower())
        self.assertNotRegex(self.source.lower(), r'manifest[^\s<>\"\']*\.json|\.bin\b')
        self.assertEqual(self.page.select('script'), [], 'Static page must not run installer code')
        for element in self.page.elements:
            attrs = element['attrs']
            self.assertNotIn('manifest', attrs)
            self.assertNotIn('download', attrs)
            self.assertFalse(any(name.startswith('on') for name in attrs))
            for key in ('href', 'src', 'action', 'data', 'formaction'):
                value = attrs.get(key, '')
                if key == 'href' and value == UPSTREAM:
                    continue  # The only allowed installation destination is external upstream.
                self.assertNotRegex(value.lower(), r'install|firmware|manifest|\.bin\b|/releases/(?:download|latest)')
                self.assertNotIn(urlsplit(value).scheme.lower(), ('javascript', 'data'))

    def test_accessible_responsive_document_and_local_assets(self):
        self.assertEqual(self.page.select('html')[0]['attrs'].get('lang'), 'en')
        self.assertEqual(len(self.page.select('h1')), 1)
        self.assertEqual(len(self.page.select('main')), 1)
        self.assertTrue(any(e['attrs'].get('name') == 'viewport' for e in self.page.select('meta')))
        self.assertIn('@media', self.source)
        self.assertIn(':focus-visible', self.source)
        ids = {e['attrs']['id'] for e in self.page.elements if 'id' in e['attrs']}
        for link in self.page.select('a'):
            href = link['attrs'].get('href', '')
            if href.startswith('#'):
                self.assertIn(href[1:], ids)
        for image in self.page.select('img'):
            self.assertTrue(image['attrs'].get('alt'))
            src = image['attrs']['src']
            self.assertFalse(urlsplit(src).scheme)
            self.assertTrue((ROOT / 'docs' / src).is_file(), f'Missing asset: {src}')
        if self.page.select('img'):
            captions = ' '.join(text(e) for e in self.page.select('figcaption'))
            self.assertIn('upstream', captions.lower())
            self.assertIn('not', captions.lower())


if __name__ == '__main__':
    unittest.main()
