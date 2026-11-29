#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${ASSETS_TEST_OUT:-$HOME/.hermes/cache/scratch/phosphor-assets-lifetime}"
mkdir -p "$OUT/include"
python3 - "$OUT" <<'PY'
import pathlib,sys
inc=pathlib.Path(sys.argv[1])/'include'
(inc/'Arduino.h').write_text('''#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
struct HostSerial { void println(const char*) {} template<class... T> void printf(const char*,T...) {} };
extern HostSerial Serial;
''')
(inc/'esp_partition.h').write_text('''#pragma once
#include <cstddef>
#include <cstdint>
using esp_err_t=int;
using esp_partition_subtype_t=uint8_t;
using esp_partition_mmap_handle_t=unsigned;
struct esp_partition_t { size_t size; size_t erase_size; };
constexpr int ESP_OK=0, ESP_PARTITION_TYPE_DATA=1, ESP_PARTITION_MMAP_DATA=0;
const esp_partition_t *esp_partition_find_first(int,esp_partition_subtype_t,const char*);
esp_err_t esp_partition_read(const esp_partition_t*,size_t,void*,size_t);
esp_err_t esp_partition_mmap(const esp_partition_t*,size_t,size_t,int,const void**,esp_partition_mmap_handle_t*);
void esp_partition_munmap(esp_partition_mmap_handle_t);
esp_err_t esp_partition_erase_range(const esp_partition_t*,size_t,size_t);
esp_err_t esp_partition_write(const esp_partition_t*,size_t,const void*,size_t);
''')
PY
c++ -std=c++11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -I"$OUT/include" -I"$ROOT/firmware/src/core" "$ROOT/firmware/test/assets_lifetime_test.cpp" "$ROOT/firmware/src/core/Assets.cpp" -o "$OUT/assets_lifetime_test"
ASAN_OPTIONS=detect_leaks=0 "$OUT/assets_lifetime_test"
