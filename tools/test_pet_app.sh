#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${PET_TEST_OUT:-$HOME/.hermes/cache/scratch/phosphor-pet-app}"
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
inline uint32_t host_now=0; inline uint32_t millis(){return host_now;} inline long random(long max){return max?std::rand()%max:0;}
inline bool isDigit(char c){return c>='0'&&c<='9';}
class String: public std::string {public: using std::string::string; String(const std::string&s):std::string(s){} void toLowerCase(){for(char&c:*this)c=std::tolower(c);} int toInt()const{return std::atoi(c_str());}};
''')
apps=(root/'firmware/src/boards/touch349/gadget/Apps.h').read_text().replace('#include "Gadget.h"','struct DateTime {int year=2026,month=1,day=1,hour=12,minute=34,second=0;}; enum class Mode {Tools, Play}; enum class Gesture {Tap,LongPress,SwipeLeft,SwipeRight,SwipeUp,SwipeDown};')
apps+='\nnamespace settings { inline bool h24(){ return true; } }\n'
(inc/'PetHost.h').write_text(apps)
(inc/'Preferences.h').write_text('''#pragma once
#include "Arduino.h"
#include <map>
#include <vector>
inline std::map<std::string,std::vector<uint8_t>> host_nvs;
inline bool host_nvs_fail=false; inline int host_writes=0;
class Preferences {std::string ns;public:
bool begin(const char*n,bool=false){ns=n;return !host_nvs_fail;} void end(){}
bool isKey(const char*k){return host_nvs.count(ns+":"+k);}
size_t getBytesLength(const char*k){return host_nvs[ns+":"+k].size();}
size_t getBytes(const char*k,void*p,size_t n){auto &v=host_nvs[ns+":"+k]; n=min(n,v.size()); memcpy(p,v.data(),n);return n;}
size_t putBytes(const char*k,const void*p,size_t n){++host_writes;if(host_nvs_fail)return 0;auto*b=(const uint8_t*)p;host_nvs[ns+":"+k]={b,b+n};return n;}
String getString(const char*k,const char*d=""){if(!isKey(k))return String(d);auto&v=host_nvs[ns+":"+k];return String(std::string(v.begin(),v.end()));}
size_t putString(const char*k,const char*v){return putBytes(k,v,strlen(v));}
uint8_t getUChar(const char*k,uint8_t d=0){return isKey(k)?host_nvs[ns+":"+k][0]:d;}
bool getBool(const char*k,bool d=false){return getUChar(k,d);}
size_t putBool(const char*k,bool v){uint8_t b=v;return putBytes(k,&b,1);}
bool remove(const char*k){return host_nvs.erase(ns+":"+k);}
};
''')
PY
G="$ROOT/firmware/src/boards/touch349/gadget"
SOURCES=("$ROOT/firmware/test/pet_app_test.cpp" "$G/PetApp.cpp")
SOURCES+=("$G/PetModel.cpp" "$G/PetSprites.cpp" "$G/Vfd.cpp" "$G/Theme.cpp" "$G/ThemeFonts.cpp")
# Catalog may be header-only or a compiled translation unit.
[[ ! -f "$G/PetCatalog.cpp" ]] || SOURCES+=("$G/PetCatalog.cpp")
c++ -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined -DPET_HOST_TEST -DBOARD_TOUCH349 -I"$OUT/include" -I"$G" "${SOURCES[@]}" -o "$OUT/pet_app_test"
"$OUT/pet_app_test" "$ROOT" "$OUT/renders"
printf 'Host app renders: %s\n' "$OUT/renders"
