#include "PetModel.h"
#include "PetCatalog.h"
#include "KantoCatalog.h"

namespace pet {
namespace {
constexpr uint32_t HATCH_MS = 180000;
constexpr uint32_t MINUTE_MS = 60000;
constexpr uint32_t HOUR_MS = 60 * MINUTE_MS;
constexpr uint32_t MAX_AGE_S = 31536000;
constexpr uint32_t OFFLINE_MS = 14 * 24 * HOUR_MS;
constexpr uint32_t FIRST_EPOCH = 1704067200;
static_assert(KANTO_COUNT == DEX_COUNT, "Pokédex bitmap must cover the catalog");

enum Need { Food, Joy, Energy, Hygiene };

template<typename T> T smaller(T a, T b) { return a < b ? a : b; }
uint8_t add(uint8_t value, unsigned delta) { return uint8_t(smaller(100u, value + delta)); }
uint8_t drop(uint8_t value, unsigned delta, uint8_t floor = 0) {
  return uint8_t(value - smaller(delta, unsigned(value - smaller(value, floor))));
}
bool empty(const State &s) {
  for (uint8_t value : s.needs) if (value) return false;
  return true;
}
State newborn(uint16_t base) {
  State s = {};
  s.species = base;
  s.needs[Food] = s.needs[Joy] = s.needs[Energy] = 80;
  s.needs[Hygiene] = 100;
  s.poop_rng = base;
  for (uint8_t &gene : s.genes) gene = 100;
  return s;
}
uint32_t roll(World &w, uint32_t bound) {
  uint32_t x = w.rng;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  w.rng = x;
  return uint32_t((uint64_t(x) * bound) >> 32);
}
void registerForm(World &w, uint16_t id, bool shiny) {
  if (id < 1 || id > DEX_COUNT) return;
  const unsigned bit = id - 1;
  w.dex[bit / 8] |= 1u << (bit % 8);
  if (shiny) w.shiny_dex[bit / 8] |= 1u << (bit % 8);
}
enum Medal : uint8_t {
  Lv10 = 1, Lv25 = 2, Lv50 = 4, Berry = 8, Week = 16, Bond = 32, Final = 64, Fit = 128
};
void medals(World &w, bool berry = false) {
  State &s = current(w);
  const auto *sp = kanto(s.species);
  if (!sp) return;
  const unsigned lv = level(s);
  const uint8_t flags = (lv >= 10 ? Lv10 : 0) | (lv >= 25 ? Lv25 : 0) |
      (lv >= 50 ? Lv50 : 0) | (berry ? Berry : 0) | (w.streak >= 7 ? Week : 0) |
      (s.bond >= 100 ? Bond : 0) | (!sp->next[0] ? Final : 0) |
      (!s.weight && lv >= 5 && !s.care_mistakes ? Fit : 0);
  uint8_t gained = flags & ~s.medals;
  s.medals |= gained;
  for (; gained; gained &= gained - 1) if (w.medal_total != UINT16_MAX) ++w.medal_total;
}
void dailyCare(World &w, uint32_t epoch) {
  if (epoch < FIRST_EPOCH) return;
  const uint32_t day = epoch / 86400u;
  if (day <= w.last_care_day) return;
  if (day == w.last_care_day + 1) {
    if (w.streak != UINT16_MAX) ++w.streak;
  } else w.streak = 1;
  w.last_care_day = day;
  if (w.best_streak < w.streak) w.best_streak = w.streak;
  current(w).bond = add(current(w).bond, 4);
}
void beginIndividual(World &w, State &s, bool shiny) {
  for (uint8_t &gene : s.genes) gene = uint8_t(90 + roll(w, 21));
  s.shiny = shiny;
}
void crack(World &w) {
  if (!w.egg_target) { w.stage = LifeStage::ChooseStarter; return; }
  if (w.active < FAMILY_COUNT) current(w) = newborn(FAMILY_IDS[w.active]);
  w.active = FAMILY_COUNT;
  w.touring = newborn(w.egg_target);
  beginIndividual(w, w.touring, w.egg_shiny);
  registerForm(w, w.touring.species, w.egg_shiny);
  w.stage = LifeStage::Companion;
  w.egg_taps = w.egg_rarity = 0;
  w.egg_elapsed_ms = w.egg_target = 0;
  w.egg_shiny = false;
  medals(w);
}
void tick(State &s, bool offline, unsigned minute) {
  if (s.sleeping) {
    s.needs[Energy] = add(s.needs[Energy], 6);
    if (minute % 4 == 0) {
      s.needs[Food] = drop(s.needs[Food], 2, 30);
      s.needs[Joy] = drop(s.needs[Joy], 1, 35);
      s.needs[Hygiene] = drop(s.needs[Hygiene], 1, 45);
    }
  } else {
    const uint8_t floor = offline ? 15 : 0;
    s.needs[Food] = drop(s.needs[Food], 2, floor);
    s.needs[Energy] = drop(s.needs[Energy], s.weight > 50 ? 2 : 1, floor);
    s.needs[Hygiene] = drop(s.needs[Hygiene], 1 + 4 * s.poops, floor);
    s.needs[Joy] = drop(s.needs[Joy], 1 + 2 * (s.needs[Food] < 30) + 2 * (s.needs[Hygiene] < 30), floor);
    if (!offline && s.needs[Food] > 40 && s.poops < 3) {
      s.poop_rng = s.poop_rng * 1664525u + 1013904223u;
      if ((s.poop_rng >> 16) % 100 < 15) ++s.poops;
    }
    if (!offline && !s.care_wait_ms) {
      for (uint8_t value : s.needs) if (value <= 10) {
        if (s.care_mistakes < UINT8_MAX) ++s.care_mistakes;
        s.bond = drop(s.bond, 1);
        s.care_wait_ms = HOUR_MS;
        break;
      }
    }
  }
}
void simulate(State &s, uint32_t ms, bool offline, World *world = nullptr) {
  if (!ms) return;
  const uint64_t age = smaller(uint64_t(s.elapsed_s) * 1000 + s.sub_ms + ms, uint64_t(MAX_AGE_S) * 1000);
  s.elapsed_s = uint32_t(age / 1000);
  s.sub_ms = uint16_t(age % 1000);
  const auto elapse = [&s, offline](uint32_t delta) {
    s.care_wait_ms -= smaller(s.care_wait_ms, delta);
    if (!offline && !s.sleeping && empty(s)) s.zero_ms = smaller(HOUR_MS, s.zero_ms + delta);
  };
  uint32_t until_tick = MINUTE_MS - s.sim_ms % MINUTE_MS;
  while (ms >= until_tick) {
    elapse(until_tick);
    ms -= until_tick;
    s.sim_ms += until_tick;
    tick(s, offline, s.sim_ms / MINUTE_MS);
    if (s.sim_ms == HOUR_MS) {
      s.sim_ms = 0;
      s.xp = uint16_t(smaller(unsigned(MAX_XP), s.xp + 30u));
      if (world) medals(*world);
    }
    until_tick = MINUTE_MS;
  }
  elapse(ms);
  s.sim_ms += ms;
}
// Historical reachability deliberately ignores health and mistakes. A care
// change must not invalidate a witnessed form or a consent already saved.
uint16_t adjacent(const State &s, uint16_t id, unsigned delay, unsigned edge = 0) {
  const auto *from = kanto(id);
  if (!from || !from->next[edge]) return 0;
  switch (from->evolution[edge]) {
    case EvolutionKind::Level:
      if (level(s) < smaller(100u, from->level[edge] + delay)) return 0;
      break;
    case EvolutionKind::Item:
    case EvolutionKind::Trade: break;
    default: return 0;
  }
  return from->next[edge];
}
bool path(const State &s, uint16_t from, uint16_t to, unsigned depth = 0) {
  if (from == to) return true;
  if (depth >= 3) return false;
  for (unsigned edge = 0; edge < 3; ++edge) {
    const auto next = adjacent(s, from, 0, edge);
    if (next && path(s, next, to, depth + 1)) return true;
  }
  return false;
}
bool transition(const State &s, uint16_t to) {
  for (unsigned edge = 0; edge < 3; ++edge) if (adjacent(s, s.species, 0, edge) == to) return true;
  return false;
}
void registerPath(World &w, const State &s, uint16_t base) {
  registerForm(w, base, s.shiny);
  if (base == s.species) return;
  for (unsigned edge = 0; edge < 3; ++edge) {
    const uint16_t next = adjacent(s, base, 0, edge);
    if (next && path(s, next, s.species)) { registerPath(w, s, next); return; }
  }
}
}

bool registered(const World &w, uint16_t id, bool shiny) {
  if (!id || id > DEX_COUNT) return false;
  const unsigned bit = id - 1;
  return (shiny ? w.shiny_dex : w.dex)[bit / 8] & (1u << (bit % 8));
}
uint16_t registeredCount(const World &w, bool shiny) {
  uint16_t count = 0;
  for (uint16_t id = 1; id <= DEX_COUNT; ++id) count += registered(w, id, shiny);
  return count;
}
void seed(World &w, uint32_t entropy) {
  if (entropy && w.stage == LifeStage::Egg && !w.egg_target && !w.egg_taps &&
      !w.egg_elapsed_ms && !registeredCount(w)) w.rng = entropy;
}

uint16_t streakMilestone(const World &w) {
  return w.streak >= 100 ? 100 : w.streak >= 30 ? 30 : w.streak >= 7 ? 7 : w.streak >= 3 ? 3 : 0;
}
const uint16_t *starterIds() {
  static const uint16_t ids[STARTER_COUNT] = {1, 4, 25, 92, 63, 74, 66, 16};
  return ids;
}
bool tapEgg(World &w) {
  if (w.stage != LifeStage::Egg || w.egg_taps >= 3) return false;
  if (++w.egg_taps == 3) crack(w);
  return true;
}
void advance(World &w, uint32_t ms) {
  if (w.stage == LifeStage::Egg) {
    w.egg_elapsed_ms = uint32_t(smaller(uint64_t(HATCH_MS), uint64_t(w.egg_elapsed_ms) + ms));
    if (w.egg_elapsed_ms == HATCH_MS) crack(w);
  } else if (w.stage == LifeStage::Companion) simulate(current(w), ms, false, &w);
}
void advanceOffline(World &w, uint32_t ms) {
  ms = smaller(ms, OFFLINE_MS);
  if (w.stage == LifeStage::Companion) simulate(current(w), ms, true, &w);
  else advance(w, ms);
}
bool chooseStarter(World &w, uint16_t id) {
  if (w.stage != LifeStage::ChooseStarter) return false;
  bool allowed = false;
  for (size_t i = 0; i < STARTER_COUNT; ++i) if (starterIds()[i] == id) allowed = true;
  const int index = familyIndex(id);
  if (!allowed || index < 0) return false;
  // Starter choice is explicit after every hatch. Choosing another family's
  // existing pet resumes that save instead of overwriting it.
  if (!current(w).species) current(w) = newborn(FAMILY_IDS[w.active]);
  w.active = uint8_t(index);
  if (!registered(w, current(w).species)) beginIndividual(w, current(w), false);
  registerForm(w, current(w).species, current(w).shiny);
  w.stage = LifeStage::Companion;
  w.egg_taps = 0;
  w.egg_elapsed_ms = 0;
  medals(w);
  return true;
}
World freshWorld() {
  World w = {};
  w.active = 1;
  w.rng = 0x6d2b79f5u;
  w.touring = newborn(0);
  for (size_t i = 0; i < FAMILY_COUNT; ++i) w.families[i] = newborn(FAMILY_IDS[i]);
  current(w).species = 0;
  return w;
}
State &current(World &w) { return w.active == FAMILY_COUNT ? w.touring : w.families[w.active]; }
const State &current(const World &w) { return w.active == FAMILY_COUNT ? w.touring : w.families[w.active]; }
bool selectTouring(World &w) {
  if (w.stage != LifeStage::Companion || !w.touring.species) return false;
  w.active = FAMILY_COUNT;
  return true;
}
bool selectFamily(World &w, uint16_t base) {
  if (w.stage != LifeStage::Companion) return false;
  const int i = familyIndex(base);
  if (i < 0) return false;
  w.active = uint8_t(i);
  if (!registered(w, current(w).species)) beginIndividual(w, current(w), false);
  registerForm(w, current(w).species, current(w).shiny);
  medals(w);
  return true;
}
uint8_t level(const State &s) { return uint8_t(1 + smaller(s.xp, MAX_XP) / 30); }
uint8_t propMask(const State &s) {
  uint8_t mask = 0;
  const uint32_t times[] = {120, 300, 600};
  for (unsigned i = 0; i < 3; ++i) if (s.elapsed_s >= times[i]) mask |= uint8_t(1u << i);
  for (unsigned i = 0; i < 5; ++i) if (level(s) >= i + 2) mask |= uint8_t(1u << (i + 3));
  return mask;
}
void advance(State &s, uint32_t ms) { simulate(s, ms, false); }
bool care(State &s, Care action) {
  if (!s.species || s.accepted) return false;
  if (action == Care::Sleep) {
    s.sleeping = !s.sleeping;
    s.zero_ms = 0;
    return true;
  }
  if (s.sleeping) return false;
  const State before = s;
  switch (action) {
    case Care::Feed: // The habitat snack uses the first berry flavor.
    case Care::BerryA:
    case Care::BerryB:
    case Care::BerryC: {
      const unsigned flavor = action == Care::Feed ? 0 : unsigned(action) - unsigned(Care::BerryA);
      // Stable per-species preference; no separate flavor table or RNG roll.
      const bool favorite = flavor == s.species % 3u;
      s.needs[Food] = add(s.needs[Food], favorite ? 35 : 25);
      if (favorite) {
        s.needs[Joy] = add(s.needs[Joy], 10);
        s.bond = add(s.bond, 2);
      }
      break;
    }
    case Care::Candy:
      s.needs[Food] = add(s.needs[Food], 10);
      s.needs[Joy] = add(s.needs[Joy], 12);
      s.weight = add(s.weight, 12);
      break;
    case Care::Pet:
      s.needs[Joy] = add(s.needs[Joy], 5);
      s.bond = add(s.bond, 1);
      break;
    case Care::Play:
      if (!s.needs[Energy]) return false;
      s.needs[Joy] = add(s.needs[Joy], 15);
      s.needs[Energy] = drop(s.needs[Energy], 10);
      s.weight = drop(s.weight, 2);
      break;
    case Care::Clean:
      s.poops = 0;
      s.needs[Hygiene] = 100;
      break;
    default: return false;
  }
  const bool changed = s.bond != before.bond || s.weight != before.weight || s.poops != before.poops ||
    s.needs[Food] != before.needs[Food] || s.needs[Joy] != before.needs[Joy] ||
    s.needs[Energy] != before.needs[Energy] || s.needs[Hygiene] != before.needs[Hygiene];
  if (changed) s.zero_ms = 0;
  return changed;
}
bool train(State &s, bool strength, uint16_t score) {
  if (!s.species || !score || s.sleeping || s.accepted || !s.needs[Energy]) return false;
  const unsigned reward = smaller(18u, strength ? score / 4u : unsigned(score));
  uint8_t &stat = strength ? s.strength : s.speed;
  if (!reward || stat == 100) return false;
  stat = add(stat, reward);
  s.needs[Energy] = drop(s.needs[Energy], reward);
  if (!strength) s.weight = drop(s.weight, reward);
  return true;
}
uint16_t pending(const State &s) {
  const auto *sp = kanto(s.species);
  if (!sp) return 0;
  if (sp->evolution[0] == EvolutionKind::Level) {
    for (uint8_t value : s.needs) if (value < 40) return 0;
    return adjacent(s, s.species, s.care_mistakes);
  }
  return adjacent(s, s.species, 0);
}
uint16_t pending(const World &w) {
  if (w.stage != LifeStage::Companion) return 0;
  const State &s = current(w);
  if (s.species == 133) {
    for (unsigned edge = 0; edge < 3; ++edge) {
      const auto next = adjacent(s, s.species, 0, edge);
      if (next && !registered(w, next)) return next;
    }
  }
  return pending(s);
}
bool offer(const State &s) { return !s.sleeping && !s.accepted && pending(s) && s.deferred_level < level(s); }
bool accept(State &s) {
  if (s.sleeping || s.accepted) return false;
  s.accepted = pending(s);
  return s.accepted != 0;
}
bool accept(World &w) {
  State &s = current(w);
  if (s.sleeping || s.accepted) return false;
  s.accepted = pending(w);
  return s.accepted != 0;
}
void defer(State &s) { if (!s.sleeping && !s.accepted && pending(s)) s.deferred_level = level(s); }
bool finish(State &s) {
  if (s.sleeping || !s.accepted || !transition(s, s.accepted)) return false;
  s.species = s.accepted;
  s.accepted = 0;
  s.deferred_level = 0;
  return true;
}
bool finish(World &w) {
  if (w.stage != LifeStage::Companion || !finish(current(w))) return false;
  registerForm(w, current(w).species, current(w).shiny);
  medals(w);
  return true;
}
bool care(World &w, Care action, uint32_t epoch) {
  if (w.stage != LifeStage::Companion || !care(current(w), action)) return false;
  dailyCare(w, epoch);
  const bool berry = action == Care::Feed ? current(w).species % 3u == 0 :
      action >= Care::BerryA && action <= Care::BerryC &&
      unsigned(action) - unsigned(Care::BerryA) == current(w).species % 3u;
  medals(w, berry);
  return true;
}
bool train(World &w, bool strength, uint16_t score, uint32_t epoch) {
  if (w.stage != LifeStage::Companion || !train(current(w), strength, score)) return false;
  dailyCare(w, epoch);
  medals(w);
  return true;
}
uint16_t battleStat(const State &s, unsigned index) {
  const auto *sp = kanto(s.species);
  if (!sp || index >= 3) return 0;
  const uint8_t base[] = {sp->atk, sp->def, sp->spe};
  const unsigned trained = index == 0 ? s.strength : index == 2 ? s.speed : 0;
  return uint16_t(unsigned(base[index]) * s.genes[index] / 100u + level(s) + trained);
}
bool canEnd(const State &s, Ending ending) {
  const auto *sp = kanto(s.species);
  if (!sp || s.accepted) return false;
  switch (ending) {
    case Ending::Farewell: return !sp->next[0] && s.elapsed_s >= 3 * 86400u;
    case Ending::Release: return true;
    case Ending::Runaway: return !s.sleeping && s.zero_ms >= HOUR_MS && empty(s);
    default: return false;
  }
}
namespace {
bool unfinished(const World &w, uint16_t base, unsigned depth = 0) {
  if (depth >= 3) return false;
  if (!registered(w, base)) return true;
  const auto *sp = kanto(base);
  if (sp) for (auto next : sp->next) if (next && unfinished(w, next, depth + 1)) return true;
  return false;
}
void rollEgg(World &w, Ending ending) {
  const unsigned bonus = smaller(30u, unsigned(w.streak)) / 3 + current(w).bond / 25;
  unsigned tier = 0;
  if (ending != Ending::Runaway) {
    const bool blessed = ending == Ending::Farewell;
    const unsigned rare = (blessed ? 45 : 27) + bonus;
    const unsigned legendary = registeredCount(w) >= 25 ? (blessed ? 10 : 3) + bonus / 3 : 0;
    const unsigned draw = roll(w, 100);
    tier = draw < legendary ? 2 : draw < legendary + rare ? 1 : 0;
  }
  // Prefer incomplete lines. Drop to a lower tier before reusing a completed line.
  for (unsigned pass = 0; pass < 2 && !w.egg_target; ++pass) {
    for (int t = int(tier); t >= 0 && !w.egg_target; --t) {
      uint16_t candidates[DEX_COUNT];
      unsigned count = 0;
      for (uint16_t id = 1; id <= DEX_COUNT; ++id) {
        const auto *sp = kanto(id);
        if (sp && sp->family == id && sp->rarity == t && (pass || unfinished(w, id)))
          candidates[count++] = id;
      }
      if (count) { w.egg_target = candidates[roll(w, count)]; w.egg_rarity = uint8_t(t); }
    }
  }
  const unsigned denom = (ending == Ending::Farewell ? 24 : 48) - bonus;
  w.egg_shiny = w.egg_target && roll(w, denom < 8 ? 8 : denom) == 0;
}
}
bool end(World &w, Ending ending) {
  if (w.stage != LifeStage::Companion || !canEnd(current(w), ending)) return false;
  const auto *sp = kanto(current(w).species);
  registerPath(w, current(w), sp->family);
  // An ending for a classic family must not discard a parked touring pet.
  // Keep the manual chooser in that case; finish the touring pet's own run
  // before rolling a replacement for it.
  if (w.active == FAMILY_COUNT || !w.touring.species) rollEgg(w, ending);
  current(w) = newborn(0);
  w.stage = LifeStage::Egg;
  w.egg_taps = 0;
  w.egg_elapsed_ms = 0;
  return true;
}

bool validate(const World &w) {
  if (w.active > FAMILY_COUNT || uint8_t(w.stage) > uint8_t(LifeStage::Companion) ||
      w.egg_elapsed_ms > HATCH_MS || w.egg_taps > 3 ||
      (w.saved_epoch && w.saved_epoch < FIRST_EPOCH)) return false;
  if (!w.rng || w.streak > w.best_streak || bool(w.last_care_day) != bool(w.streak) ||
      (w.last_care_day && (w.last_care_day < FIRST_EPOCH / 86400u || w.last_care_day > UINT32_MAX / 86400u))) return false;
  if ((w.dex[DEX_BYTES - 1] | w.shiny_dex[DEX_BYTES - 1]) & 0x80) return false;
  for (size_t i = 0; i < DEX_BYTES; ++i) if (w.shiny_dex[i] & ~w.dex[i]) return false;
  const auto *egg = kanto(w.egg_target);
  if (w.egg_target) {
    if (w.stage != LifeStage::Egg || !egg || egg->family != w.egg_target ||
        w.egg_rarity > 2 || w.egg_rarity != egg->rarity) return false;
  } else if (w.egg_rarity || w.egg_shiny || (w.active == FAMILY_COUNT && w.stage != LifeStage::Companion)) return false;
  const bool cracked = w.egg_taps == 3 || w.egg_elapsed_ms == HATCH_MS;
  if (w.stage == LifeStage::Egg && cracked) return false;
  if (w.stage == LifeStage::ChooseStarter && !cracked) return false;
  if (w.stage == LifeStage::Companion && (w.egg_taps || w.egg_elapsed_ms)) return false;
  unsigned held_medals = 0;
  for (size_t i = 0; i <= FAMILY_COUNT; ++i) {
    const State &s = i == FAMILY_COUNT ? w.touring : w.families[i];
    if (s.elapsed_s > MAX_AGE_S || s.sub_ms >= 1000 || (s.elapsed_s == MAX_AGE_S && s.sub_ms) ||
        s.xp > MAX_XP || s.xp % 10 || s.care_wait_ms > HOUR_MS || s.deferred_level > level(s) ||
        s.sim_ms >= HOUR_MS || s.poops > 3 || s.weight > 100 || s.bond > 100 || s.strength > 100 ||
        s.speed > 100 || s.zero_ms > HOUR_MS || (s.zero_ms && (s.sleeping || !empty(s)))) return false;
    for (uint8_t value : s.needs) if (value > 100) return false;
    for (uint8_t gene : s.genes) if (gene < 90 || gene > 110) return false;
    for (unsigned mask = s.medals; mask; mask &= mask - 1) ++held_medals;
    if (w.stage != LifeStage::Companion && i == w.active) {
      if (s.species || s.accepted || s.sleeping || s.shiny || s.medals) return false;
      continue;
    }
    if (i == FAMILY_COUNT && i != w.active && !s.species) {
      if (s.accepted || s.sleeping || s.shiny || s.medals) return false;
      continue;
    }
    const auto *sp = kanto(s.species);
    if (!sp || (i < FAMILY_COUNT && sp->family != FAMILY_IDS[i]) || !path(s, sp->family, s.species)) return false;
    if (s.accepted && (s.sleeping || !transition(s, s.accepted))) return false;
    if (s.shiny && !registered(w, s.species, true)) return false;
  }
  return held_medals <= w.medal_total;
}

namespace {
// PPET v4 extends v3's 40-byte records with shiny, genes and medals. The 11
// frozen legacy slots precede the touring record and the collection trailer.
// All multibyte fields are little endian; the last four bytes are FNV-1a.
constexpr size_t V1_FAMILIES = 8;
constexpr size_t V2_FAMILIES = 11;
constexpr size_t V3_FAMILIES = 11;
constexpr size_t LEGACY_RECORD = 22;
constexpr size_t V3_RECORD = 40;
constexpr size_t RECORD = 45;
constexpr uint16_t WIRE_BASES[] = {1, 4, 7, 10, 13, 16, 25, 92, 63, 66, 74};
static_assert(sizeof(WIRE_BASES) / sizeof(WIRE_BASES[0]) == FAMILY_COUNT,
              "classic wire slots must map to the fixed family catalog");
constexpr size_t V1_SIZE = 8 + LEGACY_RECORD * V1_FAMILIES + 4;
constexpr size_t V2_SIZE = 13 + LEGACY_RECORD * V2_FAMILIES + 4;
constexpr size_t V3_SIZE = 17 + V3_RECORD * V3_FAMILIES + 4;
constexpr size_t WIRE_SIZE = 17 + RECORD * (FAMILY_COUNT + 1) + 2 * DEX_BYTES + 18 + 4;
static_assert(WIRE_SIZE <= SAVE_CAPACITY, "pet save must fit settings blob");
uint32_t checksum(const uint8_t *p, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
  return h;
}
void put(uint8_t *&p, uint32_t value, unsigned width) {
  for (unsigned i = 0; i < width; ++i) { *p++ = uint8_t(value); value >>= 8; }
}
uint32_t get(const uint8_t *&p, unsigned width) {
  uint32_t value = 0;
  for (unsigned i = 0; i < width; ++i) value |= uint32_t(*p++) << (8 * i);
  return value;
}
}
size_t encode(const World &w, uint8_t *out, size_t capacity) {
  if (!out || capacity < WIRE_SIZE || !validate(w)) return 0;
  int slots[FAMILY_COUNT];
  size_t active_slot = FAMILY_COUNT;
  for (size_t i = 0; i < FAMILY_COUNT; ++i) {
    slots[i] = familyIndex(WIRE_BASES[i]);
    if (slots[i] < 0) return 0;
    if (slots[i] == w.active) active_slot = i;
  }
  uint8_t *p = out;
  *p++ = 'P'; *p++ = 'P'; *p++ = 'E'; *p++ = 'T';
  *p++ = 4; *p++ = uint8_t(FAMILY_COUNT + 1); *p++ = uint8_t(active_slot); *p++ = uint8_t(w.stage);
  *p++ = w.egg_taps; put(p, w.egg_elapsed_ms, 4); put(p, w.saved_epoch, 4);
  for (size_t i = 0; i <= FAMILY_COUNT; ++i) {
    const State &s = i == FAMILY_COUNT ? w.touring : w.families[slots[i]];
    put(p, s.elapsed_s, 4); put(p, s.sub_ms, 2); put(p, s.xp, 2);
    put(p, s.species, 2); put(p, s.accepted, 2); *p++ = s.deferred_level;
    for (uint8_t value : s.needs) *p++ = value;
    *p++ = s.sleeping ? 1 : 0; put(p, s.care_wait_ms, 4);
    put(p, s.sim_ms, 4); put(p, s.poop_rng, 4);
    *p++ = s.poops; *p++ = s.weight; *p++ = s.care_mistakes; *p++ = s.bond;
    *p++ = s.strength; *p++ = s.speed; put(p, s.zero_ms, 4);
    *p++ = s.shiny ? 1 : 0;
    for (auto gene : s.genes) *p++ = gene;
    *p++ = s.medals;
  }
  for (auto byte : w.dex) *p++ = byte;
  for (auto byte : w.shiny_dex) *p++ = byte;
  put(p, w.rng, 4); put(p, w.last_care_day, 4);
  put(p, w.streak, 2); put(p, w.best_streak, 2); put(p, w.medal_total, 2); put(p, w.egg_target, 2);
  *p++ = w.egg_rarity; *p++ = w.egg_shiny ? 1 : 0;
  put(p, checksum(out, WIRE_SIZE - 4), 4);
  return WIRE_SIZE;
}
bool decode(const uint8_t *data, size_t size, World &out) {
  if (!data || (size != V1_SIZE && size != V2_SIZE && size != V3_SIZE && size != WIRE_SIZE)) return false;
  if (data[0] != 'P' || data[1] != 'P' || data[2] != 'E' || data[3] != 'T') return false;
  const uint8_t version = size == V1_SIZE ? 1 : size == V2_SIZE ? 2 : size == V3_SIZE ? 3 : 4;
  const size_t count = version == 1 ? V1_FAMILIES : version == 2 ? V2_FAMILIES :
      version == 3 ? V3_FAMILIES : FAMILY_COUNT + 1;
  if (data[4] != version || data[5] != count || data[6] >= count ||
      (version == 1 ? data[7] != 0 : data[7] > uint8_t(LifeStage::Companion))) return false;
  const uint8_t *tail = data + size - 4;
  if (get(tail, 4) != checksum(data, size - 4)) return false;

  // Legacy slot order is a wire contract, not the current catalog's order.
  World w = freshWorld();
  w.families[w.active].species = FAMILY_IDS[w.active];
  const int active = data[6] == FAMILY_COUNT ? int(FAMILY_COUNT) : familyIndex(WIRE_BASES[data[6]]);
  if (active < 0) return false;
  w.active = uint8_t(active);
  w.stage = version == 1 ? LifeStage::Companion : LifeStage(data[7]);
  const uint8_t *p = data + 8;
  if (version >= 2) { w.egg_taps = *p++; w.egg_elapsed_ms = get(p, 4); }
  if (version >= 3) w.saved_epoch = get(p, 4);
  for (size_t i = 0; i < count; ++i) {
    const int index = i == FAMILY_COUNT ? int(FAMILY_COUNT) : familyIndex(WIRE_BASES[i]);
    if (index < 0) return false;
    State &s = size_t(index) == FAMILY_COUNT ? w.touring : w.families[index];
    s.elapsed_s = get(p, 4); s.sub_ms = uint16_t(get(p, 2)); s.xp = uint16_t(get(p, 2));
    s.species = uint16_t(get(p, 2)); s.accepted = uint16_t(get(p, 2)); s.deferred_level = *p++;
    for (uint8_t &value : s.needs) value = *p++;
    const uint8_t sleep = *p++;
    if (sleep > 1) return false;
    s.sleeping = sleep == 1;
    s.care_wait_ms = get(p, 4);
    if (version >= 3) {
      s.sim_ms = get(p, 4); s.poop_rng = get(p, 4);
      s.poops = *p++; s.weight = *p++; s.care_mistakes = *p++; s.bond = *p++;
      s.strength = *p++; s.speed = *p++; s.zero_ms = get(p, 4);
      if (version == 4) {
        const uint8_t shiny = *p++;
        if (shiny > 1) return false;
        s.shiny = shiny == 1;
        for (auto &gene : s.genes) gene = *p++;
        s.medals = *p++;
      }
    } else {
      if (s.care_wait_ms > 30000) return false;
      s.care_wait_ms = 0; // old care-XP lockout isn't a neglect penalty
    }
  }
  if (version == 4) {
    for (auto &byte : w.dex) byte = *p++;
    for (auto &byte : w.shiny_dex) byte = *p++;
    w.rng = get(p, 4); w.last_care_day = get(p, 4);
    w.streak = uint16_t(get(p, 2)); w.best_streak = uint16_t(get(p, 2));
    w.medal_total = uint16_t(get(p, 2)); w.egg_target = uint16_t(get(p, 2));
    w.egg_rarity = *p++;
    const uint8_t shiny = *p++;
    if (shiny > 1) return false;
    w.egg_shiny = shiny == 1;
  }
  if (!validate(w)) return false;
  if (version < 4) {
    // Do not register the untouched placeholder slots. Recover witnessed forms
    // from the selected companion or evidence the slot was played, not consent.
    for (size_t i = 0; i < FAMILY_COUNT; ++i) {
      const State &s = w.families[i];
      if (s.species && ((i == w.active && w.stage == LifeStage::Companion) || s.species != FAMILY_IDS[i] ||
          s.elapsed_s || s.sub_ms || s.xp || s.sleeping || s.accepted || s.bond || s.strength || s.speed ||
          s.weight || s.needs[0] != 80 || s.needs[1] != 80 || s.needs[2] != 80 || s.needs[3] != 100))
        registerPath(w, s, FAMILY_IDS[i]);
    }
    if (w.stage == LifeStage::Companion) medals(w);
  }
  out = w;
  return true;
}
}
