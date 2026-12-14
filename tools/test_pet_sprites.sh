#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/generate_pet_assets.py --check
python3 tools/kanto_assets.py
build="${TMPDIR:-$HOME/.hermes/cache/scratch}/phosphor-pet-sprites-$$"
mkdir -p "$build"
trap 'rm -rf "$build"' EXIT
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic \
  -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer \
  -Ifirmware/src/boards/touch349/gadget \
  firmware/src/boards/touch349/gadget/PetSprites.cpp \
  firmware/test/pet_sprites_test.cpp -o "$build/pet_sprites_test"
# Apple ASan does not support LeakSanitizer; production reader allocates no heap.
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$build/pet_sprites_test"
