#pragma once
#include <stddef.h>
#include <stdint.h>

namespace pet {
// Borrowed mapped bytes: keep the immutable pack alive while using any frame.
// Palette entries are little-endian RGB565 bytes (not aligned uint16_t values).
// Pixel 255 is transparent. Draw source (x,y) at
// (center_x + (x-width/2)*scale, ground_y + (y-baseline)*scale).
// baseline is maximum occupied bottom across the action, not per-frame.
struct SpriteFrame {
  const uint8_t *pixels;
  const uint8_t *palette;
  uint16_t palette_count;
  uint8_t width, height;
  uint16_t duration_ms;
  uint8_t action; // Actual action; missing requested actions fall back to idle (0).
  int baseline;
  int scale; // Integer 1..3, complete width <=150; occupied height above ground <=108.
};
class SpritePack {
 public:
  SpritePack() : data_(0), size_(0), colors_(0), count_(0) {}
  // Full validation, no allocation. On failure clears previously opened state.
  bool open(const uint8_t *data, size_t size);
  // Wraps time at action duration; clears out on failure. No allocation.
  bool frame(uint8_t action, uint32_t time_ms, SpriteFrame &out) const;
 private:
  const uint8_t *data_;
  size_t size_;
  uint16_t colors_;
  uint8_t count_;
  uint8_t baselines_[256]; // Computed once by open; no per-frame pixel scans.
};
} // namespace pet
