#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD=$(mktemp -d "${TMPDIR:-$HOME/.cache}/phosphor-integrations.XXXXXX")
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -DBOARD_TOUCH349 -fsanitize=address,undefined -fno-omit-frame-pointer -I"${ARDUINOJSON_DIR:-$HOME/Documents/Arduino/libraries/ArduinoJson/src}" "$ROOT/firmware/test/integration_config_test.cpp" -o "$BUILD/test"
ASAN_OPTIONS=detect_leaks=0 "$BUILD/test"
# Optional compile of the actual translation unit against the installed target
# headers, reusing flags only (not stale source/object files) from a prior build.
if [ "${PHOSPHOR_CHECK_TARGET:-0}" = 1 ]; then
python3 - "$ROOT" "$BUILD" <<'PY'
import json, pathlib, shlex, subprocess, sys
root, scratch = map(pathlib.Path, sys.argv[1:])
entries = json.loads((root / 'build/compile_commands.json').read_text())
entry = next(e for e in entries if e['file'].endswith('/IntegrationConfig.cpp'))
args = list(entry.get('arguments') or shlex.split(entry['command']))
args[args.index(entry['file'])] = str(root / 'firmware/src/boards/touch349/gadget/IntegrationConfig.cpp')
args[args.index('-o') + 1] = str(scratch / 'IntegrationConfig.o')
subprocess.run(args, cwd=entry['directory'], check=True)
print('integration installed-ESP32 translation-unit compile passed')
# Check the installed implementation assumptions behind the explicit host model.
# This is a source contract check, NOT execution of SDK WebServer/TCP code.
core = pathlib.Path.home() / 'Library/Arduino15/packages/esp32/hardware/esp32/3.3.12'
web = (core / 'libraries/WebServer/src/WebServer.cpp').read_text()
parser = (core / 'libraries/WebServer/src/Parsing.cpp').read_text()
client = (core / 'libraries/Network/src/NetworkClient.cpp').read_text()
assert web.index('if (_parseRequest(_currentClient)) {') < web.index('_contentLength = CONTENT_LENGTH_NOT_SET;', web.index('if (_parseRequest(_currentClient)) {')) < web.index('_clearResponseHeaders();', web.index('if (_parseRequest(_currentClient)) {'))
assert parser.index('handler->canHandle(*this, _currentMethod, _currentUri)') < parser.index('_currentHandler = handler;') < parser.index('//parse headers', parser.index('_currentHandler = handler;'))
assert 'sendErrorResponse(client, "408 Request Timeout"); return false;' in parser
assert 'client.printf("HTTP/1.1 %s' in parser and 'millis() - lastData < 50' in parser
assert 'String(_contentLength)' in web and '_responseHeaderCount++;' in web
write = client[client.index('size_t NetworkClient::write(const uint8_t'):]
assert write.index('if (!_connected || (socketFileDescriptor < 0))') < write.index('while (retry)')
source = (root / 'firmware/src/boards/touch349/gadget/IntegrationConfig.cpp').read_text()
early = source[source.index('int post('):]
assert '.send(' not in early and '.sendHeader(' not in early
assert 'MSG_DONTWAIT' in source and 's.client().fd()' in source
print('integration installed-3.3.12 lifecycle/source contracts passed (host lifecycle remains an explicit model)')
PY
fi
node - "$ROOT" <<'JS'
const fs=require('fs'), vm=require('vm'), assert=require('assert');
const src=fs.readFileSync(process.argv[2]+'/firmware/src/boards/touch349/gadget/SettingsPage.cpp','utf8');
const es=new Map(); function el(k){if(!es.has(k))es.set(k,{value:'',dataset:{},children:[],classList:{toggle(){}},append(...v){this.children.push(...v)},appendChild(v){this.children.push(v)}});return es.get(k);}
const document={querySelector:el, querySelectorAll:s=>s==='#add-mode button'?[el('a'),el('b')]:[],getElementById:k=>el('#'+k),documentElement:{},createElement:()=>el(Math.random())};
const calls=[];const context=vm.createContext({document,console,confirm:()=>true,fetch:(url,options)=>{calls.push({url,options});if(url==='/api/settings')return new Promise(()=>{});return Promise.resolve({ok:true,json:async()=>({spotify_configured:true,stocks_configured:false,stock_symbols:['DIS']})});}});
vm.runInContext(src.split('<script>')[1].split('</script>')[0],context);
(async()=>{
assert.equal(typeof el('#integration-save').onclick,'function');
el('#integration-client').value='fixture-client';el('#integration-refresh').value='fixture-refresh';
await el('#integration-save').onclick();
let post=calls.find(c=>c.options&&c.options.method==='POST');assert(post);assert.equal(post.url,'/api/integrations');
let payload=JSON.parse(post.options.body);assert.equal(payload.spotify_refresh_token,'fixture-refresh');assert(!('alpaca_key' in payload));
assert.equal(el('#integration-refresh').value,'');assert(!vm.runInContext('serialize()',context).includes('fixture-refresh'));
await el('#integration-clear-spotify').onclick();assert(calls.some(c=>c.options&&c.options.body==='{"clear_spotify":true}'));
console.log('integration settings isolation/blank/clear tests passed');
})().catch(e=>{console.error(e);process.exitCode=1});
JS
