#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD=$(mktemp -d "${TMPDIR:-$HOME/.hermes/cache/scratch}/pet-model.XXXXXX")
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
BOARD="$ROOT/firmware/src/boards/touch349/gadget"
if [ ! -f "$BOARD/PetCatalog.h" ]; then
  if [ "${1:-}" != --fixture ]; then
    printf '%s\n' 'PENDING INTEGRATION: generated PetCatalog.h absent; use --fixture for contract-only tests.' >&2
    exit 2
  fi
  printf '%s\n' 'CONTRACT ONLY: temporary catalog generated from species.json (not integrated).'
  python3 - "$ROOT/design/plugins/species.json" "$BUILD/PetCatalog.h" <<'PY'
import json,sys
c=json.load(open(sys.argv[1])); kinds={'level':'Level','item':'Item','trade':'Trade'}
with open(sys.argv[2],'w') as f:
 f.write('#pragma once\n#include "PetTypes.h"\nnamespace pet {\nstatic const uint16_t FAMILY_IDS[8]={1,4,7,10,13,16,25,92};\nstatic const Species rows[]={\n')
 for k,v in c.items():
  e=v['evolution'] or {}
  f.write('{%s,%s,"%s",%s,EvolutionKind::%s,%s,nullptr,{},0},\n'%(k,v['family'],v['name'],e.get('to',0),kinds.get(e.get('kind'),'None'),e.get('level',0)))
 f.write('};\ninline const Species* species(uint16_t id){for(const auto &s:rows)if(s.id==id)return &s;return nullptr;}\ninline int familyIndex(uint16_t id){for(int i=0;i<8;++i)if(FAMILY_IDS[i]==id)return i;return -1;}\n}\n')
PY
fi
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic -g -O1 -fno-exceptions -fno-rtti \
  -fsanitize=address,undefined -fno-omit-frame-pointer -I"$BOARD" -I"$BUILD" \
  "$ROOT/firmware/src/boards/touch349/gadget/PetModel.cpp" \
  "$ROOT/firmware/test/pet_model_test.cpp" -o "$BUILD/pet_model_test"
"$BUILD/pet_model_test"
