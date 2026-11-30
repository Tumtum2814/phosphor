#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${PROVIDER_TEST_OUT:-$HOME/.hermes/cache/scratch/phosphor-providers}"
JSON="${ARDUINOJSON_SRC:-$HOME/Documents/Arduino/libraries/ArduinoJson/src}"
mkdir -p "$OUT/include" "$OUT/renders"
python3 - "$ROOT" "$OUT" <<'PY'
import pathlib,sys
root,out=map(pathlib.Path,sys.argv[1:]); inc=out/'include'
(inc/'Arduino.h').write_text('''#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <algorithm>
#include <string>
using std::min; using std::max;
template<class T> T constrain(T v,T a,T b){return min(b,max(a,v));}
inline uint32_t host_now=1000; inline uint32_t millis(){return host_now;}
inline bool isDigit(char c){return c>='0'&&c<='9';}
class String: public std::string {public: using std::string::string; String(const std::string&s):std::string(s){} void toLowerCase(){for(char&c:*this)c=std::tolower(c);} int toInt()const{return std::atoi(c_str());}};
''')
apps=(root/'firmware/src/boards/touch349/gadget/Apps.h').read_text().replace('#include "Gadget.h"','struct DateTime {}; enum class Mode {Tools, Play}; enum class Gesture {Tap,LongPress,SwipeLeft,SwipeRight,SwipeUp,SwipeDown};')
(inc/'ProviderHost.h').write_text(apps)
(inc/'Preferences.h').write_text('''#pragma once
#include "Arduino.h"
class Preferences {public:
bool begin(const char*,bool=false){return true;} bool isKey(const char*){return false;}
String getString(const char*,const char*d=""){return String(d);} size_t putString(const char*,const char*){return 1;}
uint8_t getUChar(const char*,uint8_t d=0){return d;} bool getBool(const char*,bool d=false){return d;}
size_t putBool(const char*,bool){return 1;} bool remove(const char*){return true;}
};
''')
PY
G="$ROOT/firmware/src/boards/touch349/gadget"
FLAGS=(-std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined -I"$JSON" -I"$G")
export ASAN_OPTIONS=detect_leaks=0
bash "$ROOT/tools/test_provider_http_exchange.sh"
for NAME in models engine memory; do
 c++ "${FLAGS[@]}" "$ROOT/firmware/test/provider_${NAME}_test.cpp" "$G/ProviderModels.cpp" -o "$OUT/provider_${NAME}_test"
 "$OUT/provider_${NAME}_test"
done
c++ "${FLAGS[@]}" -DPROVIDER_HOST_TEST -DBOARD_TOUCH349 -I"$OUT/include" \
 "$ROOT/firmware/test/provider_apps_test.cpp" "$G/ProviderModels.cpp" "$G/ProviderHttpExchange.cpp" "$G/ProviderHttpBody.cpp" "$G/NetworkApps.cpp" "$G/ProviderMemory.cpp" "$G/SpotifyApp.cpp" "$G/StocksApp.cpp" "$G/Vfd.cpp" "$G/Theme.cpp" "$G/ThemeFonts.cpp" -o "$OUT/provider_apps_test"
"$OUT/provider_apps_test" "$OUT/renders"
printf 'Actual C++ framebuffer fixtures (not live): %s\n' "$OUT/renders"
