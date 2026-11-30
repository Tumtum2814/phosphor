#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${PROVIDER_TEST_OUT:-$HOME/.hermes/cache/scratch/phosphor-providers}"
mkdir -p "$OUT"
G="$ROOT/firmware/src/boards/touch349/gadget"
c++ -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined -I"$G" \
 "$ROOT/firmware/test/provider_http_exchange_test.cpp" "$G/ProviderHttpExchange.cpp" "$G/ProviderHttpBody.cpp" -o "$OUT/provider_http_exchange_test"
ASAN_OPTIONS=detect_leaks=0 "$OUT/provider_http_exchange_test"
