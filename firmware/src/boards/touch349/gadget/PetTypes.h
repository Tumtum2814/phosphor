#pragma once
#include <stddef.h>
#include <stdint.h>

namespace pet {
enum class EvolutionKind : uint8_t { None, Level, Item, Trade };
enum class Effect : uint8_t { Vine, Water, Electric, Ghost, Gust, Silk, Poison, Fire, Harden, Psychic, Rock, Ground, Fighting };
enum class PokemonType : uint8_t { None, Normal, Fire, Water, Electric, Grass, Ice, Fighting, Poison, Ground, Flying, Psychic, Bug, Rock, Ghost, Dragon, Dark, Steel, Fairy };
enum class LifeStage : uint8_t { Egg, ChooseStarter, Companion };
struct Move { const char *id; const char *name; Effect effect; };
struct Species {
  uint16_t id, family;
  const char *name;
  PokemonType primary, secondary;
  uint16_t next;
  EvolutionKind evolution;
  uint8_t evolution_level;
  const char *item;
  Move moves[2];
  uint8_t move_count;
};
constexpr size_t FAMILY_COUNT = 11;
constexpr uint16_t MAX_XP = 2970;
constexpr size_t SAVE_CAPACITY = 640;
constexpr size_t STARTER_COUNT = 8;
constexpr size_t DEX_COUNT = 151;
constexpr size_t DEX_BYTES = (DEX_COUNT + 7) / 8;
// Independent per-family saved state; only the active pet advances.
struct State {
  uint32_t elapsed_s;
  uint16_t sub_ms, xp, species, accepted;
  uint8_t deferred_level;
  uint8_t needs[4]; // food, joy, energy, hygiene
  bool sleeping;
  uint32_t care_wait_ms; // cooldown between care mistakes (legacy saves used care XP cooldown)
  uint32_t sim_ms; // phase within an hour, independent of the age cap and migrated XP
  uint32_t poop_rng;
  uint8_t poops, weight, care_mistakes, bond, strength, speed;
  uint32_t zero_ms; // continuous all-zero awake time, paused offline
  bool shiny;
  uint8_t genes[3]; // attack, defense, speed, percent (90..110)
  uint8_t medals;
};
struct World {
  State families[FAMILY_COUNT];
  uint8_t active;
  LifeStage stage;
  uint8_t egg_taps;
  uint32_t egg_elapsed_ms;
  uint32_t saved_epoch; // UTC seconds; 0 means no trusted wall clock
  State touring; // active == FAMILY_COUNT; never overwrites a classic family
  uint8_t dex[DEX_BYTES], shiny_dex[DEX_BYTES];
  uint32_t rng, last_care_day;
  uint16_t streak, best_streak, medal_total, egg_target;
  uint8_t egg_rarity;
  bool egg_shiny;
};
enum class Care : uint8_t { Pet, Feed, Play, Sleep, Clean, BerryA, BerryB, BerryC, Candy };
enum class Ending : uint8_t { Farewell, Release, Runaway };
} // namespace pet
