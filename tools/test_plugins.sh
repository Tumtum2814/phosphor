#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_BASE=${TMPDIR:-$HOME/.cache}
mkdir -p "$BUILD_BASE"
BUILD=$(mktemp -d "$BUILD_BASE/phosphor-plugins.XXXXXX")
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
set -- -std=c++11 -Wall -Wextra -Werror -pedantic
if [ "${SANITIZE:-0}" = 1 ]; then
  set -- "$@" -fsanitize=address,undefined -fno-omit-frame-pointer
fi
"${CXX:-c++}" "$@" \
  "$ROOT/firmware/test/plugin_registry_test.cpp" -o "$BUILD/plugin_registry_test"
"$BUILD/plugin_registry_test"

# Stage unmodified production sources/headers; double only hardware boundaries.
python3 - "$ROOT" "$BUILD" <<'PY'
from pathlib import Path
import shutil
import sys
root, build = map(Path, sys.argv[1:])
source = root / 'firmware/src/boards/touch349/gadget'
gadget = build / 'src/boards/touch349/gadget'
gadget.mkdir(parents=True)
for name in ('Apps.cpp', 'Apps.h', 'PluginRegistry.h', 'Gadget.h', 'Radio.h',
             'Settings.h', 'Settings.cpp', 'SettingsPage.cpp', 'Stations.h', 'Theme.h', 'Px.h', 'Vfd.h', 'ToolApps.h',
             'GameFener.h', 'GameBlackjack.h', 'GameRunner.h'):
    shutil.copyfile(source / name, gadget / name)
core = build / 'src/core'
core.mkdir(parents=True)
shutil.copyfile(root / 'firmware/src/core/state.h', core / 'state.h')
(core / 'Board.h').write_text('#pragma once\n#include "state.h"\nstruct DateTime {};\n')
(core / 'net.h').write_text('#pragma once\ninline void Net_SetTimezone(const char *) {}\n')
hw = build / 'src/hw'
hw.mkdir(parents=True)
(hw / 'i2c_bsp.h').write_text('#pragma once\nstruct I2cMasterBus {};\n')
(build / 'Arduino.h').write_text(r'''#pragma once
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <string>
#include <algorithm>
#include <type_traits>
#define PROGMEM
class String : public std::string {
public:
  using std::string::operator=;
  String() {}
  String(const char *s) : std::string(s ? s : "") {}
  String(const std::string &s) : std::string(s) {}
  template <typename T, typename std::enable_if<std::is_integral<T>::value, int>::type = 0>
  String(T n) : std::string(std::to_string(n)) {}
  String(float n, unsigned digits = 2) {
    char b[80]; std::snprintf(b, sizeof(b), "%.*f", int(digits), double(n)); assign(b);
  }
  void replace(const char *from, const char *to) {
    size_t p = 0; const size_t n = std::strlen(from);
    while ((p = find(from, p)) != npos) { std::string::replace(p, n, to); p += std::strlen(to); }
  }
  void trim() {
    size_t a = find_first_not_of(" \t\r\n"), b = find_last_not_of(" \t\r\n");
    assign(a == npos ? "" : substr(a, b - a + 1));
  }
  String substring(size_t a, size_t b = npos) const {
    return a >= size() ? String() : String(substr(a, b == npos ? npos : b - a));
  }
  int indexOf(char c, size_t start = 0) const { size_t p = find(c, start); return p == npos ? -1 : int(p); }
  bool startsWith(const char *p) const { return compare(0, std::strlen(p), p) == 0; }
  int toInt() const { return int(std::strtol(c_str(), nullptr, 10)); }
  float toFloat() const { return std::strtof(c_str(), nullptr); }
  void toLowerCase() { for (char &c : *this) c = char(std::tolower(static_cast<unsigned char>(c))); }
  void concat(const char *s, size_t n) { append(s, n); }
};
using std::min;
using std::max;
template <typename T, typename L, typename H> T constrain(T value, L low, H high) {
  return std::max(T(low), std::min(value, T(high)));
}
struct SerialType {
  template <typename... T> void printf(const char *, T...) {}
  void println(const char *) {}
};
inline SerialType &hostSerial() { static SerialType s; return s; }
#define Serial hostSerial()
''')
(build / 'LittleFS.h').write_text(r'''#pragma once
#include "Arduino.h"
#include <fstream>
#include <memory>
#include <iterator>
inline bool &hostFailWrites() { static bool fail = false; return fail; }
inline bool &hostFailRename() { static bool fail = false; return fail; }
class File {
  std::shared_ptr<std::fstream> stream;
public:
  File() {}
  File(const std::string &path, bool write) : stream(new std::fstream(path,
    write ? (std::ios::out | std::ios::trunc) : std::ios::in)) {}
  explicit operator bool() const { return stream && bool(*stream); }
  size_t print(const String &s) {
    if (hostFailWrites()) return 0;
    *stream << s; return *stream ? s.size() : 0;
  }
  String readString() { return std::string(std::istreambuf_iterator<char>(*stream), {}); }
  void close() { if (stream) stream->close(); }
};
class HostFS {
  std::string path(const char *p) { return std::string(std::getenv("PHOSPHOR_TEST_FS")) + p; }
public:
  bool begin(bool, const char *, int, const char *) { return true; }
  bool exists(const char *p) { std::ifstream f(path(p)); return bool(f); }
  File open(const char *p, const char *mode) { return File(path(p), mode[0] == 'w'); }
  bool remove(const char *p) { return std::remove(path(p).c_str()) == 0; }
  bool rename(const char *a, const char *b) { return !hostFailRename() && std::rename(path(a).c_str(), path(b).c_str()) == 0; }
};
inline HostFS &hostFS() { static HostFS fs; return fs; }
#define LittleFS hostFS()
''')
(build / 'Preferences.h').write_text('''#pragma once
struct Preferences {
  void begin(const char *, bool) {} bool getBool(const char *, bool v) { return v; }
  void putBool(const char *, bool) {} void end() {}
};
''')
(build / 'esp_partition.h').write_text('''#pragma once
#include <cstdint>
enum { ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, ESP_PARTITION_SUBTYPE_DATA_FAT };
struct esp_partition_t {
  void *flash_chip; int type, subtype; uint32_t address, size, erase_size; char label[20]; bool readonly;
};
inline const esp_partition_t *esp_partition_find_first(int, int, const char *) { return nullptr; }
''')
(build / 'esp_littlefs.h').write_text('''#pragma once
#include "esp_partition.h"
enum { ESP_OK };
struct esp_vfs_littlefs_conf_t {
  const char *base_path; const esp_partition_t *partition; bool format_if_mount_failed, read_only;
};
inline int esp_vfs_littlefs_register(const esp_vfs_littlefs_conf_t *) { return -1; }
inline void esp_vfs_littlefs_unregister_partition(const esp_partition_t *) {}
''')
PY
GADGET="$BUILD/src/boards/touch349/gadget"
"${CXX:-c++}" "$@" -Wno-unused-parameter \
  -DBOARD_TOUCH349 -DPHOSPHOR_APPS_INTEGRATION -I"$BUILD" -I"$GADGET" -I"$BUILD/src/core" \
  "$ROOT/firmware/test/plugin_registry_test.cpp" "$GADGET/Apps.cpp" "$GADGET/Settings.cpp" \
  "$GADGET/SettingsPage.cpp" -o "$BUILD/apps_plugin_test"
PHOSPHOR_TEST_FS="$BUILD" "$BUILD/apps_plugin_test"

# Execute the actual embedded web script; no browser/network or device writes.
node - "$ROOT" <<'JS'
const fs = require('fs'), vm = require('vm'), assert = require('assert');
const source = fs.readFileSync(process.argv[2] + '/firmware/src/boards/touch349/gadget/SettingsPage.cpp', 'utf8');
const script = source.split('<script>')[1].split('</script>')[0];
class Element {
  constructor() { this.children = []; this.value = ''; this.dataset = {}; this.classList = { toggle() {} }; }
  set innerHTML(value) { this.children = []; this.html = value; }
  get innerHTML() { return this.html || ''; }
  append(...children) { this.children.push(...children); }
  appendChild(child) { this.children.push(child); }
}
const elements = new Map();
const element = key => { if (!elements.has(key)) elements.set(key, new Element()); return elements.get(key); };
const orientationButtons = [element('orientation-normal'), element('orientation-upside')];
orientationButtons[0].dataset.v = '0'; orientationButtons[1].dataset.v = '1';
const document = {
  querySelector: element, querySelectorAll: selector => selector === '#add-mode button' ? [element('mode-search'), element('mode-url')] :
    selector === '#rotate180 button' ? orientationButtons : [],
  createElement: () => new Element(), getElementById: id => element('#' + id), documentElement: {}
};
const context = vm.createContext({ document, assert, console, fetch: () => new Promise(() => {}) });
vm.runInContext(script, context);
assert(source.includes('id="rotate180"'), 'settings page must expose the orientation control');
vm.runInContext(`
S = Object.assign(S, parse('rotate180=0\\nplugin=future-one|0\\nplugin=future-two|1\\n'));
assert(serialize().includes('plugin=future-one|0\\n'), 'web save must preserve uninstalled disabled preference');
assert(serialize().includes('plugin=future-two|1\\n'), 'web save must preserve multiple preferences');
assert(serialize().includes('rotate180=0\\n'), 'web settings must serialize orientation');
render(); document.querySelectorAll('#rotate180 button')[1].onclick();
assert.equal(S.rotate180, '1', 'upside-down control must select the rotated orientation');
assert(serialize().includes('rotate180=1\\n'), 'selected orientation must be persisted');
console.log('web plugin preference tests passed');
S = Object.assign(S, parse('plugin=future-one|0\\nplugin_available=installed|Installed|Kurulu|1\\n'));
render();
let labels = $('#plugins').children;
assert.equal(labels.length, 1, 'web settings must render only the registered plugin');
const checkbox = labels[0].children[0];
assert.equal(checkbox.type, 'checkbox');
assert.equal(checkbox.checked, true);
checkbox.checked = false; checkbox.onchange();
assert(serialize().includes('plugin=installed|0\\n'), 'checkbox must update persisted preference payload');
assert(serialize().includes('plugin=future-one|0\\n'), 'checkbox must not discard uninstalled preference');
assert(!serialize().includes('plugin_available='), 'read-only metadata must not be submitted');
S.lang = 'tr'; render();
assert.equal($('#plugins').children[0].children[1], 'Kurulu');
console.log('web plugin checkbox tests passed');
`, context);
JS
