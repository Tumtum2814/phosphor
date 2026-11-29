#pragma once
#include "PetTypes.h"

namespace pet {
World freshWorld(); // active Charmander family; all eight families initialized
State &current(World &world);
const State &current(const World &world);
bool selectFamily(World &world, uint16_t base_id);
uint8_t level(const State &state);
uint8_t propMask(const State &state); // bit0..7 grass,flowers,mushrooms,stump,pond,shelter,well,windmill
void advance(State &state, uint32_t elapsed_ms);
bool care(State &state, Care action); // changed needs/sleep; XP only for meaningful improvement and cooldown
uint16_t pending(const State &state); // eligible adjacent target, item/trade remain explicit through accept
bool offer(const State &state);
bool accept(State &state);
void defer(State &state);
bool finish(State &state); // only finishes an already accepted adjacent transition
bool validate(const World &world);
// Explicit versioned wire format with checksum; no raw struct serialization.
size_t encode(const World &world, uint8_t *out, size_t capacity);
bool decode(const uint8_t *data, size_t size, World &out); // leave out unchanged on failure
} // namespace pet
