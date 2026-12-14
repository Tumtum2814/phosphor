#include "../src/boards/touch349/gadget/PetTime.h"
#include <cassert>

int main() {
  using pet::civilSeconds;
  assert(civilSeconds(2024, 1, 1, 0, 0, 0) == 1704067200u);
  assert(civilSeconds(2024, 3, 1, 0, 0, 0) - civilSeconds(2024, 2, 29, 0, 0, 0) == 86400u);
  assert(civilSeconds(2025, 2, 29, 0, 0, 0) == 0);
  assert(civilSeconds(2023, 12, 31, 23, 59, 59) == 0);
  assert(civilSeconds(2026, 12, 9, 24, 0, 0) == 0);
  assert(civilSeconds(2100, 1, 1, 0, 0, 0) == 0);
  const uint32_t seen = 1704067200u;
  assert(pet::awayMilliseconds(seen, seen + 61, 1000) == 60000u);
  assert(pet::awayMilliseconds(seen, seen + 1, 1500) == 0);
  assert(pet::awayMilliseconds(seen, seen - 1, 0) == 0);
  assert(pet::awayMilliseconds(0, seen, 0) == 0);
  assert(pet::awayMilliseconds(seen, seen + 30u * 86400, 0) == 14u * 86400000);
}
