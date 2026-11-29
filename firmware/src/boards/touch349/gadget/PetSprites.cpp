#include "PetSprites.h"
#include <string.h>

namespace pet {
namespace {
uint16_t le16(const uint8_t *p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
int scaleFor(uint8_t width, int baseline) {
  int s = 3;
  while (s > 0 && (int(width) * s > 150 || baseline * s > 108)) --s;
  return s;
}
}

bool SpritePack::open(const uint8_t *data, size_t size) {
  data_ = 0; size_ = 0; colors_ = 0; count_ = 0;
  memset(baselines_, 0, sizeof baselines_);
  if (!data || size < 7 || memcmp(data, "TPK2", 4) != 0) return false;
  const uint8_t count = data[4];
  const uint16_t colors = le16(data + 5);
  if (!count || !colors || colors > 255) return false;
  size_t offset = 7 + size_t(colors) * 2;
  if (offset > size) return false;
  for (unsigned a = 0; a < count; ++a) {
    if (size - offset < 4) return false;
    const uint8_t id = data[offset], w = data[offset+1], h = data[offset+2], n = data[offset+3];
    offset += 4;
    if (!w || !h || !n || baselines_[id]) return false;
    const size_t durations = size_t(n) * 2;
    const size_t area = size_t(w) * h;
    // Each factor <=255; even 32-bit size_t cannot overflow these products.
    const size_t pixels = area * n;
    if (durations > size - offset) return false;
    for (unsigned f = 0; f < n; ++f)
      if (!le16(data + offset + size_t(f)*2)) return false;
    offset += durations;
    if (pixels > size - offset) return false;
    unsigned baseline = 0;
    for (unsigned f = 0; f < n; ++f) {
      bool occupied = false;
      for (size_t i = 0; i < area; ++i) {
        const uint8_t p = data[offset + size_t(f)*area + i];
        if (p == 255) continue;
        if (p >= colors) return false;
        occupied = true;
        const unsigned bottom = unsigned(i / w) + 1;
        if (bottom > baseline) baseline = bottom;
      }
      if (!occupied) return false;
    }
    if (!scaleFor(w, int(baseline))) return false;
    baselines_[id] = uint8_t(baseline);
    offset += pixels;
  }
  if (offset != size || !baselines_[0]) return false;
  data_ = data; size_ = size; colors_ = colors; count_ = count;
  return true;
}

bool SpritePack::frame(uint8_t action, uint32_t time_ms, SpriteFrame &out) const {
  out = SpriteFrame();
  if (!data_ || !size_) return false;
  if (!baselines_[action]) action = 0;
  size_t offset = 7 + size_t(colors_) * 2;
  for (unsigned a = 0; a < count_; ++a) {
    const uint8_t id = data_[offset], w = data_[offset+1], h = data_[offset+2], n = data_[offset+3];
    offset += 4;
    const size_t area = size_t(w) * h;
    const uint8_t *durations = data_ + offset;
    const uint8_t *pixels = durations + size_t(n)*2;
    if (id == action) {
      uint32_t total = 0;
      for (unsigned f = 0; f < n; ++f) total += le16(durations + size_t(f)*2);
      uint32_t time = time_ms % total;
      for (unsigned f = 0; f < n; ++f) {
        const uint16_t duration = le16(durations + size_t(f)*2);
        if (time < duration) {
          out.pixels = pixels + size_t(f)*area;
          out.palette = data_ + 7; out.palette_count = colors_;
          out.width = w; out.height = h; out.duration_ms = duration; out.action = id;
          out.baseline = baselines_[id]; out.scale = scaleFor(w, out.baseline);
          return true;
        }
        time -= duration;
      }
    }
    offset += size_t(n)*2 + area*n;
  }
  return false;
}
} // namespace pet
