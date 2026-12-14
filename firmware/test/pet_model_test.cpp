#include "PetModel.h"
#include "PetCatalog.h"
#include "KantoCatalog.h"
#include <assert.h>
#include <initializer_list>
#include <stdio.h>
#include <string.h>

using namespace pet;
namespace {
constexpr uint32_t MINUTE = 60000;
constexpr uint32_t HOUR = 60 * MINUTE;
constexpr uint32_t DAY = 24 * HOUR;
constexpr size_t V3_SIZE = 461;
constexpr size_t WIRE_SIZE = 617;
constexpr size_t FIRST_RECORD = 17;
constexpr size_t RECORD_SIZE = 45;
using Bytes = uint8_t[SAVE_CAPACITY];

void needs(State &s, uint8_t food, uint8_t joy, uint8_t energy, uint8_t hygiene) {
  s.needs[0] = food; s.needs[1] = joy; s.needs[2] = energy; s.needs[3] = hygiene;
}
void expectNeeds(const State &s, uint8_t food, uint8_t joy, uint8_t energy, uint8_t hygiene) {
  assert(s.needs[0] == food && s.needs[1] == joy && s.needs[2] == energy && s.needs[3] == hygiene);
}
World ready(uint16_t id = 4) {
  World w = freshWorld();
  for (unsigned i = 0; i < 3; ++i) assert(tapEgg(w));
  assert(chooseStarter(w, id));
  return w;
}
void writeLE(uint8_t *where, uint32_t value, unsigned width) {
  for (unsigned i = 0; i < width; ++i) where[i] = uint8_t(value >> (8 * i));
}
void seal(uint8_t *data, size_t size) {
  uint32_t checksum = 2166136261u;
  for (size_t i = 0; i < size - 4; ++i) checksum = (checksum ^ data[i]) * 16777619u;
  writeLE(data + size - 4, checksum, 4);
}
void same(const World &a, const World &b) {
  Bytes x, y;
  assert(encode(a, x, sizeof(x)) == WIRE_SIZE && encode(b, y, sizeof(y)) == WIRE_SIZE);
  assert(!memcmp(x, y, WIRE_SIZE));
}
World reload(const World &w) {
  Bytes bytes;
  assert(encode(w, bytes, sizeof(bytes)) == WIRE_SIZE);
  World result = {};
  assert(decode(bytes, WIRE_SIZE, result));
  same(w, result);
  return result;
}
void reject(const uint8_t *bytes, size_t size) {
  const World before = ready(25);
  World out = before;
  assert(!decode(bytes, size, out));
  same(before, out);
}
void eggAndFamilies() {
  const uint16_t starters[STARTER_COUNT] = {1, 4, 25, 92, 63, 74, 66, 16};
  for (size_t i = 0; i < STARTER_COUNT; ++i) assert(starterIds()[i] == starters[i]);
  World w = freshWorld();
  assert(w.stage == LifeStage::Egg && current(w).species == 0 && !selectFamily(w, 1));
  advance(w, 3 * MINUTE - 1);
  assert(tapEgg(w) && !chooseStarter(w, 4));
  w = reload(w);
  advance(w, 1);
  assert(w.stage == LifeStage::ChooseStarter && w.egg_elapsed_ms == 3 * MINUTE);
  advance(w, DAY);
  assert(!tapEgg(w) && !chooseStarter(w, 999) && chooseStarter(w, 63));
  assert(current(w).species == 63 && w.stage == LifeStage::Companion);
  expectNeeds(current(w), 80, 80, 80, 100);
  for (size_t i = 0; i < FAMILY_COUNT; ++i) {
    assert(selectFamily(w, FAMILY_IDS[i]));
    assert(current(w).species == FAMILY_IDS[i]);
    assert(level(current(w)) == 1);
    advance(w, uint32_t(i * HOUR));
  }
  w = reload(w);
  assert(!selectFamily(w, 999));
  for (size_t i = 0; i < FAMILY_COUNT; ++i) {
    assert(selectFamily(w, FAMILY_IDS[i]));
    assert(level(current(w)) == i + 1);
  }
}
void hourlyLevelAndChunking() {
  World w = ready(); State &s = current(w);
  assert(care(s, Care::Feed) && s.xp == 0);
  advance(w, HOUR - 1);
  assert(level(s) == 1);
  w = reload(w);
  advance(w, 1);
  assert(level(s) == 2 && s.xp == 30);
  assert(care(s, Care::Sleep));
  advance(w, HOUR);
  assert(level(s) == 3 && s.sleeping && s.elapsed_s == 7200);

  World a = ready(), b = a;
  advance(a, 2 * HOUR + 1);
  for (unsigned i = 0; i < 120; ++i) { advance(b, MINUTE / 2); advance(b, MINUTE / 2); }
  advance(b, 1);
  same(a, b);
  const uint32_t start = UINT32_MAX - 10, now = 20;
  advance(b, now - start);
  assert(current(b).sub_ms == 32);
  for (unsigned i = 0; i < 10; ++i) advance(a, UINT32_MAX);
  assert(current(a).elapsed_s == 31536000 && current(a).sub_ms == 0 && level(current(a)) == 100);
  assert(propMask(current(a)) == 255 && validate(a));
}
void awakeDrainPoopAndMistakes() {
  World w = ready(); State &s = current(w);
  needs(s, 31, 50, 90, 34); s.poops = 1; s.weight = 51;
  advance(w, MINUTE - 1); expectNeeds(s, 31, 50, 90, 34);
  advance(w, 1); expectNeeds(s, 29, 45, 88, 29);
  assert(s.poops == 1 && !s.care_mistakes);
  needs(s, 10, 80, 80, 80); s.bond = 2;
  advance(w, MINUTE);
  assert(s.care_mistakes == 1 && s.bond == 1 && s.care_wait_ms == HOUR);
  advance(w, HOUR - 1);
  assert(s.care_mistakes == 1 && s.bond == 1 && s.care_wait_ms == 1);
  advance(w, 1);
  assert(s.care_mistakes == 2 && !s.bond);

  w = ready();
  // Keep it well fed across ticks: RNG state must survive repeated saves.
  World uninterrupted = w;
  for (unsigned i = 0; i < 120; ++i) {
    care(current(w), Care::Feed); care(current(uninterrupted), Care::Feed);
    advance(w, MINUTE); advance(uninterrupted, MINUTE);
    w = reload(w);
    assert(current(w).poops <= 3);
  }
  same(w, uninterrupted);
  assert(s.poops == 3 && care(s, Care::Clean) && !s.poops && s.needs[3] == 100);
}
void sleepAndOffline() {
  World w = ready(); State &s = current(w);
  needs(s, 34, 36, 10, 46);
  s.poops = 2;
  assert(care(s, Care::Sleep));
  assert(!care(s, Care::Feed) && !train(s, true, 100));
  advance(w, MINUTE); expectNeeds(s, 34, 36, 16, 46);
  advance(w, 47 * MINUTE); expectNeeds(s, 30, 35, 100, 45);
  assert(s.poops == 2 && !s.care_mistakes && !canEnd(s, Ending::Runaway));
  assert(care(s, Care::Sleep));
  advance(w, MINUTE); expectNeeds(s, 28, 32, 99, 36);

  w = ready(); needs(s, 80, 80, 14, 100); s.bond = 6;
  advanceOffline(w, UINT32_MAX);
  assert(s.elapsed_s == 14 * 86400u && level(s) == 100);
  expectNeeds(s, 15, 15, 14, 15);
  assert(!s.poops && !s.care_mistakes && s.bond == 6 && !canEnd(s, Ending::Runaway));
  assert(w.families[0].elapsed_s == 0);
  w = freshWorld(); advanceOffline(w, UINT32_MAX);
  assert(w.stage == LifeStage::ChooseStarter && w.egg_elapsed_ms == 3 * MINUTE);
  advanceOffline(w, DAY);
  assert(w.stage == LifeStage::ChooseStarter && current(w).species == 0);
}
void careAndTraining() {
  World w = ready(); State &s = current(w);
  needs(s, 20, 30, 80, 20); s.poops = 3;
  assert(care(s, Care::BerryA)); expectNeeds(s, 45, 30, 80, 20);
  assert(care(s, Care::BerryB)); expectNeeds(s, 80, 40, 80, 20);
  assert(s.bond == 2 && care(s, Care::Pet) && s.bond == 3 && s.needs[1] == 45);
  assert(care(s, Care::Candy)); expectNeeds(s, 90, 57, 80, 20);
  assert(s.weight == 12 && care(s, Care::Clean));
  assert(!s.poops && s.needs[3] == 100 && !care(s, Care::Clean));
  assert(care(s, Care::Play) && s.weight == 10 && s.needs[2] == 70);
  assert(!train(s, true, 3));
  assert(train(s, true, 4) && s.strength == 1 && s.needs[2] == 69);
  assert(train(s, true, UINT16_MAX) && s.strength == 19 && s.needs[2] == 51);
  assert(train(s, false, 7) && s.speed == 7 && s.weight == 3 && s.needs[2] == 44);
  assert(!s.xp && !care(s, Care(255)) && !train(s, false, 0));
  reload(w);
}
void evolution() {
  World w = ready(); State &s = current(w);
  // Normal ageing and care, not a seeded level, reach the first transition.
  assert(care(s, Care::Sleep));
  advance(w, 15 * HOUR);
  assert(level(s) == 16 && !offer(s));
  assert(care(s, Care::Sleep));
  assert(!pending(s));
  assert(care(s, Care::BerryB)); assert(care(s, Care::Play)); assert(care(s, Care::Clean));
  assert(pending(s) == 5 && offer(s));
  defer(s); assert(!offer(s) && pending(s) == 5);
  assert(accept(s) && s.species == 4 && s.accepted == 5);
  advance(w, 2 * HOUR); // even if neglected during persisted consent, don't revoke it
  assert(!pending(s) && s.care_mistakes);
  w = reload(w);
  assert(finish(s) && s.species == 5 && !s.accepted && !s.deferred_level);
  assert(!finish(s) && validate(w));

  w = ready(); s.xp = 450; s.care_mistakes = 1;
  assert(!pending(s) && !accept(s));
  advanceOffline(w, HOUR);
  needs(s, 40, 40, 40, 39); assert(!pending(s));
  s.needs[3] = 40; assert(offer(s)); defer(s); assert(!offer(s));
  assert(care(s, Care::Sleep)); advance(w, HOUR); assert(care(s, Care::Sleep));
  needs(s, 40, 40, 40, 40); assert(offer(s));

  unsigned forms = 0, transitions = 0;
  for (uint16_t base : FAMILY_IDS) {
    assert(selectFamily(w, base));
    State &form = current(w); form.xp = MAX_XP;
    while (pending(form)) {
      ++forms;
      const uint16_t target = species(form.species)->next;
      assert(accept(form)); reload(w); assert(finish(form));
      assert(form.species == target); ++transitions;
    }
    ++forms;
  }
  assert(forms == 32 && transitions == 21);
  w = ready(25); needs(current(w), 0, 0, 0, 0);
  assert(pending(current(w)) == 26 && accept(current(w)) && finish(current(w)));
  assert(selectFamily(w, 92)); current(w).species = 93; current(w).xp = 720;
  needs(current(w), 0, 0, 0, 0);
  assert(pending(current(w)) == 94 && accept(current(w)) && finish(current(w)) && validate(w));
}
void endings() {
  World w = ready(); State &s = current(w);
  needs(s, 1, 1, 1, 1);
  advance(w, MINUTE); expectNeeds(s, 0, 0, 0, 0);
  advance(w, HOUR - 1); assert(!canEnd(s, Ending::Runaway));
  advanceOffline(w, DAY); assert(!canEnd(s, Ending::Runaway));
  w = reload(w); advance(w, 1);
  assert(w.stage == LifeStage::Companion && canEnd(s, Ending::Runaway));
  assert(care(s, Care::Pet) && !canEnd(s, Ending::Runaway));
  advance(w, MINUTE + HOUR);
  assert(end(w, Ending::Runaway) && w.stage == LifeStage::Egg && current(w).species == 0);
  assert(w.egg_target && w.egg_rarity == 0);
  w = reload(w);
  const auto target = w.egg_target;
  advanceOffline(w, 3 * MINUTE);
  assert(w.stage == LifeStage::Companion && w.active == FAMILY_COUNT && current(w).species == target);
  w = ready(25);
  assert(!canEnd(current(w), Ending::Farewell));
  assert(accept(current(w)) && !end(w, Ending::Release) && finish(current(w)));
  advanceOffline(w, 3 * DAY - 1);
  assert(!canEnd(current(w), Ending::Farewell));
  advance(w, 1);
  assert(end(w, Ending::Farewell));
  w = ready();
  assert(selectFamily(w, 25) && accept(current(w)) && finish(current(w)));
  assert(selectFamily(w, 4) && end(w, Ending::Release));
  advance(w, 3 * MINUTE);
  assert(selectFamily(w, 25) && current(w).species == 26);
  assert(selectTouring(w) && w.active == FAMILY_COUNT);
  assert(selectFamily(w, 4) && current(w).species == 4 && !current(w).xp);
  reload(w);
}
size_t legacyBytes(uint8_t *data, bool v1, LifeStage stage) {
  const uint16_t bases[] = {1, 4, 7, 10, 13, 16, 25, 92, 63, 66, 74};
  const size_t count = v1 ? 8 : 11;
  const size_t header = v1 ? 8 : 13;
  const size_t size = header + count * 22 + 4;
  memset(data, 0, size);
  memcpy(data, "PPET", 4); data[4] = v1 ? 1 : 2; data[5] = uint8_t(count); data[6] = 1;
  data[7] = v1 ? 0 : uint8_t(stage);
  if (!v1 && stage != LifeStage::Companion) { data[8] = stage == LifeStage::Egg ? 1 : 3; writeLE(data + 9, 12345, 4); }
  for (size_t i = 0; i < count; ++i) {
    uint8_t *r = data + header + 22 * i;
    writeLE(r + 8, bases[i], 2);
    r[13] = 64; r[14] = 82; r[15] = 46; r[16] = 72;
  }
  uint8_t *active = data + header + 22;
  if (stage == LifeStage::Companion) {
    writeLE(active, 54321, 4); writeLE(active + 4, 999, 2);
    writeLE(active + 6, 1060, 2); writeLE(active + 8, 5, 2); writeLE(active + 10, 6, 2);
    active[12] = 36; active[13] = 0; // accepted transition despite health; XP remainder must survive
    writeLE(active + 18, 30000, 4);
    data[header + 17] = 1; // different family asleep
  } else writeLE(active + 8, 0, 2);
  seal(data, size);
  return size;
}
void migration() {
  for (unsigned version = 1; version <= 2; ++version) {
    Bytes bytes;
    const size_t n = legacyBytes(bytes, version == 1, LifeStage::Companion);
    World w = freshWorld();
    assert(decode(bytes, n, w) && w.stage == LifeStage::Companion && w.active == 1 && !w.saved_epoch);
    State &s = current(w);
    assert(s.species == 5 && s.accepted == 6 && s.xp == 1060 && s.deferred_level == 36 && level(s) == 36);
    assert(s.elapsed_s == 54321 && s.sub_ms == 999 && !s.sim_ms && !s.care_wait_ms && !s.care_mistakes);
    expectNeeds(s, 0, 82, 46, 72);
    assert(w.families[0].sleeping && w.families[8].species == 63 && w.families[9].species == 66 && w.families[10].species == 74);
    w = reload(w); assert(finish(s) && s.species == 6);
    advance(w, HOUR - 1); assert(s.xp == 1060);
    advance(w, 1); assert(s.xp == 1090);
    for (size_t cut = 0; cut < n; ++cut) reject(bytes, cut);
    bytes[(version == 1 ? 8 : 13) + 17] = 2; seal(bytes, n); reject(bytes, n);
  }
  for (LifeStage stage : {LifeStage::Egg, LifeStage::ChooseStarter}) {
    Bytes bytes;
    const size_t n = legacyBytes(bytes, false, stage);
    World w = ready();
    assert(decode(bytes, n, w) && w.stage == stage && w.egg_elapsed_ms == 12345);
    assert(w.egg_taps == (stage == LifeStage::Egg ? 1 : 3) && current(w).species == 0);
    w = reload(w); advance(w, 3 * MINUTE); assert(chooseStarter(w, 66));
  }
}
void codec() {
  World w = ready(); State &s = current(w);
  w.saved_epoch = 1704067200;
  s.bond = 7; s.strength = 8; s.speed = 9; s.care_mistakes = 3; s.weight = 23;
  s.poops = 2; s.poop_rng = 0x12345678; s.care_wait_ms = 3333;
  s.sim_ms = 7777; s.zero_ms = 90; needs(s, 0, 0, 0, 0);
  reload(w);
  Bytes good;
  assert(encode(w, good, sizeof(good)) == WIRE_SIZE);
  assert(!memcmp(good, "PPET", 4) && good[4] == 4 && good[5] == 12);
  for (size_t n = 0; n < WIRE_SIZE; ++n) {
    reject(good, n);
    Bytes output; memset(output, 0xab, sizeof(output));
    assert(!encode(w, output, n)); for (uint8_t value : output) assert(value == 0xab);
  }
  assert(!encode(w, nullptr, WIRE_SIZE));
  reject(nullptr, WIRE_SIZE); reject(good, WIRE_SIZE + 1); reject(good, SIZE_MAX);
  for (size_t i = 0; i < WIRE_SIZE; ++i) for (unsigned bit = 0; bit < 8; ++bit) {
    Bytes changed; memcpy(changed, good, WIRE_SIZE); changed[i] ^= uint8_t(1u << bit); reject(changed, WIRE_SIZE);
  }
  struct Mutation { size_t offset; uint32_t value; unsigned width; };
  const Mutation bad[] = {
    {4, 3, 1}, {5, 10, 1}, {6, 12, 1}, {7, 3, 1}, {8, 1, 1}, {13, 1704067199, 4},
    {FIRST_RECORD + 0, 31536001, 4}, {FIRST_RECORD + 4, 1000, 2}, {FIRST_RECORD + 6, 1, 2},
    {FIRST_RECORD + 8, 4, 2}, {FIRST_RECORD + 8, 2, 2}, {FIRST_RECORD + 10, 2, 2},
    {FIRST_RECORD + 12, 2, 1}, {FIRST_RECORD + 13, 101, 1}, {FIRST_RECORD + 17, 2, 1},
    {FIRST_RECORD + 18, HOUR + 1, 4}, {FIRST_RECORD + 22, HOUR, 4}, {FIRST_RECORD + 30, 4, 1},
    {FIRST_RECORD + 31, 101, 1}, {FIRST_RECORD + 33, 101, 1}, {FIRST_RECORD + 34, 101, 1},
    {FIRST_RECORD + 35, 101, 1}, {FIRST_RECORD + 36, 1, 4},
    {FIRST_RECORD + RECORD_SIZE + 36, HOUR + 1, 4}, {FIRST_RECORD + RECORD_SIZE + 17, 1, 1},
    {FIRST_RECORD + 40, 2, 1}, {FIRST_RECORD + 41, 89, 1}, {FIRST_RECORD + 43, 111, 1},
    {FIRST_RECORD + 44, 0xff, 1}, {557 + 18, 0x80, 1}, {557 + 19, 0x80, 1},
    {595, 0, 4}, {599, UINT32_MAX, 4}, {603, 1, 2}, {609, 25, 2}, {612, 2, 1},
  };
  for (const auto &m : bad) {
    Bytes changed; memcpy(changed, good, WIRE_SIZE); writeLE(changed + m.offset, m.value, m.width);
    seal(changed, WIRE_SIZE); reject(changed, WIRE_SIZE);
  }
}
void v4Save() {
  Bytes bytes;
  const size_t size = encode(ready(), bytes, sizeof(bytes));
  assert(size == WIRE_SIZE && bytes[4] == 4);
}
void v3Migration() {
  const uint16_t frozen[] = {1, 4, 7, 10, 13, 16, 25, 92, 63, 66, 74};
  uint8_t bytes[V3_SIZE] = {};
  memcpy(bytes, "PPET", 4);
  bytes[4] = 3; bytes[5] = 11; bytes[6] = 8; bytes[7] = 2;
  writeLE(bytes + 13, 1704067200, 4);
  for (size_t i = 0; i < 11; ++i) {
    auto *r = bytes + 17 + 40 * i;
    writeLE(r + 8, frozen[i], 2);
    r[13] = r[14] = r[15] = 80; r[16] = 100;
    writeLE(r + 26, frozen[i], 4);
  }
  auto *r = bytes + 17 + 40 * 8;
  writeLE(r, 90000, 4); writeLE(r + 4, 125, 2); writeLE(r + 6, 450, 2);
  writeLE(r + 8, 64, 2); writeLE(r + 10, 65, 2); r[12] = 15;
  r[13] = 0; r[14] = 0; r[15] = 0; r[16] = 0;
  writeLE(r + 18, 15000, 4); writeLE(r + 22, 22222, 4); writeLE(r + 26, 0xff884400, 4);
  r[30] = 3; r[31] = 20; r[32] = 4; r[33] = 15; r[34] = 10; r[35] = 5;
  writeLE(r + 36, 3456, 4); seal(bytes, sizeof(bytes));
  for (size_t n = 0; n < sizeof(bytes); ++n) reject(bytes, n);
  World w = freshWorld();
  assert(decode(bytes, sizeof(bytes), w) && w.active == familyIndex(63) && w.saved_epoch == 1704067200);
  State &s = current(w);
  assert(s.elapsed_s == 90000 && s.sub_ms == 125 && s.xp == 450 && s.deferred_level == 15);
  assert(s.species == 64 && s.accepted == 65 && s.care_wait_ms == 15000 && s.sim_ms == 22222);
  assert(s.poop_rng == 0xff884400 && s.poops == 3 && s.weight == 20 && s.care_mistakes == 4);
  assert(s.bond == 15 && s.strength == 10 && s.speed == 5 && s.zero_ms == 3456);
  assert(!w.streak && !s.shiny && s.genes[0] == 100 && s.genes[1] == 100 && s.genes[2] == 100);
  assert(registeredCount(w) == 2 && registered(w, 63) && registered(w, 64) && !registered(w, 65));
  w = reload(w);
  assert(finish(w) && registered(w, 65) && registeredCount(w) == 3);
  reload(w);
  r[17] = 2; seal(bytes, sizeof(bytes)); reject(bytes, sizeof(bytes));
}
void dailyCollection() {
  World w = ready();
  constexpr uint32_t start = 1704067200;
  assert(care(w, Care::BerryB, 0) && !w.streak && (current(w).medals & 8));
  for (unsigned day = 0; day < 7; ++day) {
    assert(care(w, Care::Pet, start + day * 86400u));
    assert(care(w, Care::Pet, start + day * 86400u + 1));
    assert(w.streak == day + 1 && w.best_streak == w.streak);
    w = reload(w);
  }
  assert(w.streak == 7 && streakMilestone(w) == 7 && (current(w).medals & 16));
  assert(care(w, Care::Pet, start) && w.streak == 7);
  assert(care(w, Care::Pet, start + 9 * 86400u) && w.streak == 1 && w.best_streak == 7);
  assert(w.medal_total == 2);
  const auto attack = battleStat(current(w), 0);
  assert(train(w, true, 40, start + 9 * 86400u) && battleStat(current(w), 0) == attack + 10);
  assert(battleStat(current(w), 3) == 0);
  assert(end(w, Ending::Release) && w.medal_total == 2 && w.best_streak == 7);
  w = reload(w);
  const auto target = w.egg_target;
  advance(w, 3 * MINUTE); assert(current(w).species == target);
  assert(selectFamily(w, 1));
  assert(end(w, Ending::Release) && !w.egg_target); // no eviction of the parked companion
  advance(w, 3 * MINUTE); assert(chooseStarter(w, 4));
  assert(selectTouring(w) && current(w).species == target);
  reload(w);
}
void timedMedalsIgnoreTickChunkSize() {
  World a = ready();
  current(a).xp = 90;
  current(a).sim_ms = HOUR - 1;
  World b = a;
  advance(a, 2 * HOUR);
  advance(b, 1);
  assert(current(b).medals & 128);
  advance(b, 2 * HOUR - 1);
  same(a, b);
}
void farewellImprovesEggRolls() {
  World w = ready(25);
  assert(accept(w) && finish(w));
  current(w).elapsed_s = 3 * 86400u;
  unsigned farewellRare = 0, releasedRare = 0, farewellShiny = 0, releasedShiny = 0;
  for (uint32_t seed = 1; seed <= 4096; ++seed) {
    World a = w, b = w;
    a.rng = b.rng = seed * 0x9e3779b9u;
    assert(end(a, Ending::Farewell) && end(b, Ending::Release));
    assert(a.egg_rarity < 2 && b.egg_rarity < 2); // legendary is locked before 25 forms
    farewellRare += a.egg_rarity == 1;
    releasedRare += b.egg_rarity == 1;
    farewellShiny += a.egg_shiny;
    releasedShiny += b.egg_shiny;
  }
  assert(farewellRare > releasedRare && farewellShiny > releasedShiny && releasedShiny != 0);
}
void completeKanto() {
  World w = ready();
  bool rolledShiny = false, rare = false, legendary = false;
  for (unsigned run = 0; run < 1000 && registeredCount(w) < DEX_COUNT; ++run) {
    assert(end(w, Ending::Release));
    const uint16_t target = w.egg_target;
    const uint8_t tier = w.egg_rarity;
    const bool shiny = w.egg_shiny;
    assert(target && kanto(target)->family == target && kanto(target)->rarity == tier);
    if (tier == 2) assert(registeredCount(w) >= 25);
    rolledShiny |= shiny; rare |= tier == 1; legendary |= tier == 2;
    w = reload(w);
    assert(tapEgg(w) && tapEgg(w) && tapEgg(w));
    assert(current(w).species == target && current(w).shiny == shiny && registered(w, target));
    if (shiny) assert(registered(w, target, true));
    uint8_t genes[3]; memcpy(genes, current(w).genes, sizeof(genes));
    current(w).xp = MAX_XP;
    for (uint16_t next = pending(w); next; next = pending(w)) {
      assert(accept(w) && current(w).accepted == next);
      w = reload(w);
      assert(finish(w) && current(w).species == next && registered(w, next));
      if (shiny) assert(registered(w, next, true));
      assert(!memcmp(genes, current(w).genes, sizeof(genes)));
    }
  }
  assert(registeredCount(w) == DEX_COUNT && rare && legendary && rolledShiny && registeredCount(w, true));
  assert(registered(w, 134) && registered(w, 135) && registered(w, 136) && registered(w, 151));
  assert(!registered(w, 0) && !registered(w, 152));
  reload(w);
}
}
int main() {
  v4Save();
  hourlyLevelAndChunking(); eggAndFamilies(); awakeDrainPoopAndMistakes(); sleepAndOffline();
  careAndTraining(); evolution(); endings(); migration(); v3Migration(); codec();
  dailyCollection(); timedMedalsIgnoreTickChunkSize(); farewellImprovesEggRolls(); completeKanto();
  puts("pet model tests passed: life cycle, timed care and evolution, endings, v1-v3 migration and v4 codec");
}
