#pragma once
#include "PetTypes.h"

namespace pet {
World freshWorld(); // starts with a persistent egg; hatch before play
void seed(World &world, uint32_t entropy); // first unrolled egg only
bool registered(const World &world, uint16_t id, bool shiny = false);
uint16_t registeredCount(const World &world, bool shiny = false);
const uint16_t *starterIds();
bool tapEgg(World &world); // three taps open the initial chooser or hatch a rolled egg
void advance(World &world, uint32_t elapsed_ms); // timed hatch and live companion clock
// At most 14 days per catch-up. Offline awake drain stops at 15 without raising
// already lower needs; no new mistakes/poops and the runaway timer pauses.
void advanceOffline(World &world, uint32_t elapsed_ms);
bool chooseStarter(World &world, uint16_t species_id); // allowed only after hatch
State &current(World &world);
const State &current(const World &world);
bool selectFamily(World &world, uint16_t base_id);
bool selectTouring(World &world); // resume the rolled companion without changing classic slots
uint16_t streakMilestone(const World &world); // current UTC care streak's highest earned milestone
uint8_t level(const State &state);
uint8_t propMask(const State &state); // bit0..7 grass,flowers,mushrooms,stump,pond,shelter,well,windmill
void advance(State &state, uint32_t elapsed_ms);
bool care(State &state, Care action); // true if care changed the pet, never awards XP
bool care(World &world, Care action, uint32_t epoch); // 0/invalid epoch cannot register a day
bool train(State &state, bool strength, uint16_t score);
bool train(World &world, bool strength, uint16_t score, uint32_t epoch);
uint16_t battleStat(const State &state, unsigned index); // attack, defense, speed
uint16_t pending(const State &state); // eligible adjacent target, item/trade remain explicit through accept
uint16_t pending(const World &world); // Eevee prefers an unregistered branch
bool offer(const State &state);
bool accept(State &state);
bool accept(World &world);
void defer(State &state);
bool finish(State &state); // only finishes an already accepted adjacent transition
bool finish(World &world);
bool canEnd(const State &state, Ending ending);
bool end(World &world, Ending ending); // complete a witnessed ending; resets only the active slot
bool validate(const World &world);
// Explicit v4 format with checksum; v1-v3 decode into v4 state by frozen family ID.
size_t encode(const World &world, uint8_t *out, size_t capacity);
bool decode(const uint8_t *data, size_t size, World &out); // leave out unchanged on failure
} // namespace pet
