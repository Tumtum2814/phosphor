#pragma once
#include <stddef.h>
#include <stdint.h>

namespace pet {
enum class EvolutionKind : uint8_t { None, Level, Item, Trade };
enum class Effect : uint8_t { Vine, Water, Electric, Ghost, Gust, Silk, Poison, Fire, Harden };
struct Move { const char *id; const char *name; Effect effect; };
struct Species {
  uint16_t id, family;
  const char *name;
  uint16_t next;
  EvolutionKind evolution;
  uint8_t evolution_level;
  const char *item;
  Move moves[2];
  uint8_t move_count;
};
constexpr size_t FAMILY_COUNT = 8;
constexpr uint16_t MAX_XP = 2970;
constexpr size_t SAVE_CAPACITY = 512;
// Independent per-family saved state. Elapsed time advances only while the app is open.
struct State {
  uint32_t elapsed_s;
  uint16_t sub_ms, xp, species, accepted;
  uint8_t deferred_level;
  uint8_t needs[4]; // food, joy, energy, hygiene
  bool sleeping;
  uint32_t care_wait_ms;
};
struct World { State families[FAMILY_COUNT]; uint8_t active; };
enum class Care : uint8_t { Pet, Feed, Play, Sleep, Clean };
} // namespace pet
