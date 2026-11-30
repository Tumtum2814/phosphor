import unittest
import spotify_authorize as helper

class DeviceTests(unittest.TestCase):
    def test_reject_remote_and_ambiguous_targets(self):
        for value in ('https://example.com', 'http://8.8.8.8', 'http://user:pass@192.168.1.2', 'http://192.168.1.2/path', 'http://192.168.1.2?x=1', 'http://192.168.1.2#x', 'http://example.com', 'http://127.0.0.1'):
            with self.subTest(value=value), self.assertRaises(ValueError):
                helper.validate_device(value)
    def test_lan(self):
        self.assertEqual(helper.validate_device('http://192.168.25.47'), 'http://192.168.25.47')

class OAuthTests(unittest.TestCase):
    def test_non_object_provider_responses_fail_cleanly(self):
        from unittest.mock import patch
        for token in (None, [], 'unexpected'):
            with self.subTest(token=token), patch.object(helper, 'request_json', return_value=token):
                with self.assertRaises(ValueError):
                    helper.transfer('http://192.168.25.47', 'fixture-client', 'fixture-code', 'fixture-verifier')
        for status in (None, [], 'unexpected'):
            with self.subTest(status=status), patch.object(helper, 'request_json', side_effect=[{'refresh_token':'fixture-refresh'}, {}, status]):
                with self.assertRaises(ValueError):
                    helper.transfer('http://192.168.25.47', 'fixture-client', 'fixture-code', 'fixture-verifier')

    def test_callback_state_and_error(self):
        self.assertEqual(helper.callback_result('/callback?state=fixture-state&code=fixture-code', 'fixture-state'), 'fixture-code')
        for path in ('/callback?state=wrong&code=fixture-code', '/callback?state=fixture-state&error=access_denied', '/callback?state=fixture-state&code=x&code=y', '/other?state=fixture-state&code=x'):
            with self.assertRaises(ValueError):
                helper.callback_result(path, 'fixture-state')
    def test_loopback_server_fixture_and_timeout(self):
        import io
        from unittest.mock import patch
        captured = {}
        class FakeServer:
            def __init__(self, address, handler):
                captured['address'] = address
                self.handler = handler
                self.count = 0
            def __enter__(self): return self
            def __exit__(self, *args): pass
            def handle_request(self):
                h = object.__new__(self.handler)
                h.path = '/callback?state=fixture-state&code=fixture-code'
                h.headers = {'Host': '127.0.0.1:8765'}
                h.send_response = lambda code: captured.update(code=code)
                h.send_header = lambda *args: None
                h.end_headers = lambda: None
                h.wfile = io.BytesIO()
                h.send_error = lambda *args: None
                self.count += 1
                h.path = (first_path if self.count == 1
                          else '/callback?state=fixture-state&code=fixture-code')
                h.do_GET()
        for first_path in ('/callback?state=wrong-state&error=access_denied',
                           '/callback?' + '&'.join('x%d=1' % i for i in range(13))):
            with patch.object(helper, 'HTTPServer', FakeServer), patch('sys.stdout', new_callable=io.StringIO) as output:
                code = helper.receive_code('fixture-state', 'https://accounts.spotify.com/authorize?fixture', True)
                self.assertEqual(code, 'fixture-code')
                self.assertNotIn('fixture-code', output.getvalue())
                self.assertEqual(captured['address'], ('127.0.0.1', 8765))
                self.assertEqual(captured['code'], 200)
                with self.assertRaises(ValueError):
                    helper.receive_code('fixture-state', 'fixture-url', True, timeout=0)

    def test_failed_readback_is_not_success(self):
        from unittest.mock import patch
        with patch.object(helper, 'request_json', side_effect=[{'refresh_token':'fixture-refresh'}, {}, {'spotify_configured':False}]):
            with self.assertRaises(ValueError):
                helper.transfer('http://192.168.25.47','fixture-client','fixture-code','fixture-verifier')

    def test_transfer_posts_then_verifies(self):
        from unittest.mock import patch
        calls = []
        def fake(url, data=None, headers=None):
            calls.append((url, data, headers))
            if url == 'https://accounts.spotify.com/api/token':
                return {'refresh_token': 'fixture-refresh'}
            return {'has_spotify_client': True, 'has_spotify_refresh': True, 'spotify_configured': True}
        with patch.object(helper, 'request_json', fake, create=True):
            self.assertTrue(helper.transfer('http://192.168.25.47', 'fixture-client', 'fixture-code', 'fixture-verifier'))
        self.assertEqual(len(calls), 3)
        self.assertEqual(calls[1][2]['X-Phosphor'], '1')
        self.assertIsNone(calls[2][1])

if __name__ == '__main__':
    unittest.main()
