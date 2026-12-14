#pragma once
#include <stdint.h>

namespace pet {

enum class GameKind : uint8_t { Agility, Strength };

// Transient minigame state for the 640x172 layout. The caller supplies active
// elapsed time and fresh press events, and owns navigation and pet rewards.
struct Game {
  GameKind kind = GameKind::Agility;
  uint16_t score = 0;
  bool finished = true;

  void start(GameKind mode) {
    *this = Game{};
    kind = mode;
    finished = false;
    if (kind == GameKind::Agility) spawnBall();
    else bagTimeMs_ = BagDurationMs;
  }

  void advance(uint32_t dt) {
    if (finished) return;
    cooldownMs_ = dt >= cooldownMs_ ? 0 : cooldownMs_ - dt;
    if (kind == GameKind::Strength) {
      bagTimeMs_ = dt >= bagTimeMs_ ? 0 : bagTimeMs_ - dt;
      finished = bagTimeMs_ == 0;
      return;
    }

    // Fixed 10 ms physics steps, independent of render cadence. Split dt
    // before adding the remainder so even UINT32_MAX is safe. Without taps
    // only three short volleys can elapse, bounding the catch-up loop.
    const uint32_t tail = dt % StepMs + stepRemainder_;
    uint32_t steps = dt / StepMs + tail / StepMs;
    stepRemainder_ = tail % StepMs;
    while (steps > 0 && !finished) {
      stepBall();
      --steps;
    }
  }

  bool tap(int x, int y) {
    if (finished || cooldownMs_ || x < 40 || x > 580 || y < Ceiling || y > Floor) return false;
    const int32_t dx = x - targetX();
    const int32_t dy = y - targetY();
    if (dx * dx + dy * dy > hitRadius() * hitRadius()) return false;

    if (score < UINT16_MAX) ++score;
    if (kind == GameKind::Strength) {
      cooldownMs_ = 100;
    } else {
      cooldownMs_ = 180;
      vy_ = -880;
    }
    return true;
  }

  int targetX() const { return kind == GameKind::Strength ? 320 : x_; }
  int targetY() const { return kind == GameKind::Strength ? 100 : y_ / UnitsPerPixel; }
  int hitRadius() const { return kind == GameKind::Strength ? 40 : 22; }
  uint8_t misses() const { return misses_; }
  // Agility counts down to the next drop; Strength to the end of the round.
  uint32_t remainingMs() const {
    if (finished) return 0;
    if (kind == GameKind::Strength) return bagTimeMs_;
    int y = y_, vy = vy_;
    uint32_t ms = 0;
    while (y < Floor * UnitsPerPixel) {
      stepVertical(y, vy);
      ms += StepMs;
    }
    return ms - stepRemainder_;
  }

private:
  enum { StepMs = 10, UnitsPerPixel = 1000, Ceiling = 54, Floor = 146, MaxMisses = 3 };
  enum { BagDurationMs = 10000 };
  uint32_t bagTimeMs_ = 0;
  uint32_t cooldownMs_ = 0;
  uint32_t stepRemainder_ = 0;
  uint8_t misses_ = 0;
  int x_ = 180;
  int y_ = 78 * UnitsPerPixel;
  int vx_ = 2;
  int vy_ = 0;

  void spawnBall() {
    const bool fromRight = misses_ % 2 != 0;
    x_ = fromRight ? 440 : 180;
    vx_ = fromRight ? -2 : 2;
    y_ = 78 * UnitsPerPixel;
    vy_ = 0;
    cooldownMs_ = 0;
  }

  void stepVertical(int &y, int &vy) const {
    const int difficulty = score / 5;
    vy += 8 + 2 * (difficulty < 4 ? difficulty : 4);
    y += vy;
    if (y < Ceiling * UnitsPerPixel) {
      y = Ceiling * UnitsPerPixel;
      vy = 0;
    }
  }

  void stepBall() {
    x_ += vx_;
    if (x_ == 64 || x_ == 556) vx_ = -vx_;
    stepVertical(y_, vy_);
    if (y_ >= Floor * UnitsPerPixel) {
      if (++misses_ == MaxMisses) {
        y_ = Floor * UnitsPerPixel;
        finished = true;
      } else {
        spawnBall();
      }
    }
  }
};

} // namespace pet
