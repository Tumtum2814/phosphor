#!/usr/bin/env python3
"""Authorize Spotify with PKCE locally, then save write-only device credentials."""

import ipaddress
import re
from urllib.parse import urlsplit

def validate_device(value):
    u = urlsplit(value)
    if (u.scheme != 'http' or u.username or u.password or u.path not in ('', '/')
            or u.query or u.fragment or not u.hostname or any(c.isspace() for c in value)):
        raise ValueError('Device must be an HTTP LAN address without credentials, query or path')
    host = u.hostname
    try:
        ip = ipaddress.ip_address(host)
        allowed = ip.version == 4 and any(ip in ipaddress.ip_network(n) for n in ('10.0.0.0/8', '172.16.0.0/12', '192.168.0.0/16', '169.254.0.0/16'))
    except ValueError:
        allowed = bool(re.fullmatch(r'(?:[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?\.)+local', host))
    if not allowed or (u.port is not None and not 1 <= u.port <= 65535):
        raise ValueError('Device must be a trusted LAN IP or .local hostname')
    return value.rstrip('/')

import argparse
import base64
import hashlib
import json
import secrets
import time
import webbrowser
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import parse_qs, urlencode
from urllib.request import Request, build_opener, HTTPRedirectHandler, ProxyHandler

REDIRECT = 'http://127.0.0.1:8765/callback'
SCOPES = 'user-read-playback-state user-read-currently-playing user-modify-playback-state playlist-read-private playlist-read-collaborative'

class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        raise ValueError('Redirect refused')

def request_json(url, data=None, headers=None):
    # Disable proxies (LAN credentials must not pass through an environment proxy)
    # and refuse redirects, particularly HTTP POST credential redirects.
    opener = build_opener(ProxyHandler({}), NoRedirect())
    with opener.open(Request(url, data=data, headers=headers or {}), timeout=30) as response:
        raw = response.read(65537)
        if len(raw) > 65536:
            raise ValueError('Response too large')
        return json.loads(raw)

def callback_result(path, state):
    u = urlsplit(path)
    q = parse_qs(u.query, keep_blank_values=True, max_num_fields=12)
    if u.path != '/callback' or q.get('state') != [state] or 'error' in q:
        raise ValueError('Authorization callback rejected')
    codes = q.get('code', [])
    if len(codes) != 1 or not codes[0]:
        raise ValueError('Authorization callback rejected')
    return codes[0]

def transfer(device, client_id, code, verifier):
    device = validate_device(device)
    token = request_json('https://accounts.spotify.com/api/token', urlencode({
        'grant_type': 'authorization_code', 'client_id': client_id, 'code': code,
        'redirect_uri': REDIRECT, 'code_verifier': verifier,
    }).encode(), {'Content-Type': 'application/x-www-form-urlencoded'})
    if not isinstance(token, dict):
        raise ValueError('Invalid token response')
    refresh = token.get('refresh_token')
    if not isinstance(refresh, str) or not 1 <= len(refresh) <= 2048 or not all(33 <= ord(c) <= 126 for c in refresh):
        raise ValueError('No valid refresh token returned')
    endpoint = device + '/api/integrations'
    request_json(endpoint, json.dumps({'spotify_client_id': client_id, 'spotify_refresh_token': refresh}).encode(),
                 {'Content-Type': 'application/json', 'X-Phosphor': '1'})
    status = request_json(endpoint)
    if not isinstance(status, dict) or not all(status.get(k) is True for k in ('has_spotify_client', 'has_spotify_refresh', 'spotify_configured')):
        raise ValueError('Device did not confirm configured flags')
    return True

def receive_code(state, authorize_url, no_browser=False, timeout=180):
    result = {}
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, format, *args):
            pass  # Never log callback URL, authorization code or state.
        def do_GET(self):
            if len(self.path) > 8192 or self.headers.get('Host') != '127.0.0.1:8765':
                self.send_error(400, 'Invalid callback')
                return
            try:
                code = callback_result(self.path, state)
            except ValueError:
                self.send_error(400, 'Authorization callback rejected')
                try:
                    query = parse_qs(urlsplit(self.path).query, max_num_fields=12)
                except ValueError:
                    return
                if urlsplit(self.path).path == '/callback' and query.get('state') == [state] and 'error' in query:
                    result['error'] = True
                return
            result['code'] = code
            self.send_response(200)
            self.send_header('Content-Type', 'text/plain')
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            self.wfile.write(b'Authorization received. You may close this tab.')
    with HTTPServer(('127.0.0.1', 8765), Handler) as server:
        server.timeout = 0.5
        if no_browser:
            print(authorize_url)
        elif not webbrowser.open(authorize_url):
            print(authorize_url)
        deadline = time.monotonic() + timeout
        while not result and time.monotonic() < deadline:
            server.handle_request()
    if 'code' not in result:
        raise ValueError('Authorization denied or timed out')
    return result['code']

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--device', required=True, type=validate_device, help='Trusted LAN HTTP device base URL')
    parser.add_argument('--client-id', required=True, help='Spotify app client ID (not a client secret)')
    parser.add_argument('--no-browser', action='store_true', help='Print authorization URL instead of opening browser')
    args = parser.parse_args()
    if not re.fullmatch(r'[A-Za-z0-9]{1,64}', args.client_id):
        parser.error('Client ID must contain 1–64 ASCII letters/digits')
    verifier = secrets.token_urlsafe(64)
    state = secrets.token_urlsafe(32)
    challenge = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).rstrip(b'=').decode()
    url = 'https://accounts.spotify.com/authorize?' + urlencode({
        'response_type': 'code', 'client_id': args.client_id, 'redirect_uri': REDIRECT,
        'scope': SCOPES, 'state': state, 'code_challenge_method': 'S256', 'code_challenge': challenge,
    })
    print('Use only trusted private Wi-Fi: device HTTP and default NVS storage are not encrypted.')
    try:
        code = receive_code(state, url, args.no_browser)
        transfer(args.device, args.client_id, code, verifier)
    except (OSError, ValueError, KeyError):
        # Do not print exception details: provider errors may include credential URLs/bodies.
        print('Authorization/setup failed. Check app redirect, device address and network; retry locally.')
        return 1
    print('Device confirmed Spotify configured flags. This does not verify provider playback.')
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
