#include "PetGames.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

using pet::Game;
using pet::GameKind;

static void agility_moves_and_hits_the_ball() {
  Game game;
  assert(game.finished && !game.tap(180, 78));
  game.start(GameKind::Agility);
  assert(!game.finished && game.kind == GameKind::Agility && game.score == 0);
  const int initialX = game.targetX();
  const int initialY = game.targetY();
  game.advance(250);
  assert(game.targetX() != initialX && game.targetY() > initialY);
  assert(!game.tap(639, game.targetY()));
  assert(!game.tap(initialX, initialY));
  const int hitY = game.targetY();
  assert(game.tap(game.targetX(), hitY) && game.score == 1);
  assert(!game.tap(game.targetX(), hitY));
  game.advance(100);
  assert(game.targetY() < hitY);
  game.advance(79);
  assert(!game.tap(game.targetX(), game.targetY()));
  game.advance(1);
  assert(game.tap(game.targetX(), game.targetY()) && game.score == 2);
}

static void agility_gives_the_player_time_to_react() {
  Game game;
  game.start(GameKind::Agility);
  const uint32_t flightTime = game.remainingMs();
  assert(flightTime > 1000);
  game.advance(1000);
  assert(game.remainingMs() == flightTime - 1000);
  assert(!game.finished && game.misses() == 0);
  assert(game.tap(game.targetX(), game.targetY()));
  const uint32_t nextDrop = game.remainingMs();
  assert(nextDrop > 0);
  game.advance(nextDrop - 1);
  assert(game.remainingMs() == 1 && game.misses() == 0);
  game.advance(1);
  assert(game.misses() == 1 && game.remainingMs() > 0);
}

static void agility_finishes_after_three_drops() {
  Game game;
  game.start(GameKind::Agility);
  assert(game.tap(game.targetX(), game.targetY()));
  for (uint8_t drop = 1; drop <= 3; ++drop) {
    assert(!game.finished);
    for (int tick = 0; tick < 300 && game.misses() < drop; ++tick) {
      game.advance(10);
      assert(game.targetX() >= 40 && game.targetX() <= 580);
      assert(game.targetY() >= 54 && game.targetY() <= 146);
    }
    assert(game.misses() == drop && game.score == 1);
  }
  assert(game.finished && !game.tap(game.targetX(), game.targetY()));
  assert(game.remainingMs() == 0);
}

static void agility_has_frame_independent_motion_and_bounded_catch_up() {
  Game coarse;
  coarse.start(GameKind::Agility);
  Game fine = coarse;
  coarse.advance(247);
  for (int i = 0; i < 19; ++i) fine.advance(13);
  assert(coarse.targetX() == fine.targetX() && coarse.targetY() == fine.targetY());
  assert(coarse.tap(coarse.targetX(), coarse.targetY()));
  assert(fine.tap(fine.targetX(), fine.targetY()));
  coarse.advance(414);
  for (int i = 0; i < 6; ++i) fine.advance(69);
  assert(coarse.targetX() == fine.targetX() && coarse.targetY() == fine.targetY());
  assert(coarse.misses() == fine.misses() && coarse.finished == fine.finished);

  coarse.advance(UINT32_MAX);
  fine.advance(10000);
  assert(coarse.finished && fine.finished && coarse.misses() == 3 && fine.misses() == 3);
  assert(coarse.targetX() == fine.targetX() && coarse.targetY() == fine.targetY());
}

static void agility_score_saturates_without_ending_play() {
  Game game;
  game.start(GameKind::Agility);
  for (uint32_t hit = 0; hit <= UINT16_MAX; ++hit) {
    assert(game.tap(game.targetX(), game.targetY()));
    game.advance(180);
  }
  assert(game.score == UINT16_MAX && !game.finished);
}

static void strength_counts_timed_hits_on_the_bag() {
  Game game;
  game.start(GameKind::Strength);
  const int x = game.targetX();
  const int y = game.targetY();
  assert(!game.finished && game.remainingMs() == 10000);
  assert(!game.tap(639, y) && !game.tap(x, 53));
  assert(!game.tap(x - 45, y + 15));
  assert(!game.tap(INT_MAX, INT_MIN));
  assert(!game.tap(x + game.hitRadius() + 1, y));
  assert(game.tap(x + game.hitRadius(), y) && game.score == 1);
  assert(!game.tap(x, y));
  game.advance(99);
  assert(!game.tap(x, y));
  game.advance(1);
  assert(game.tap(x, y) && game.score == 2);
  game.advance(9899);
  assert(!game.finished && game.remainingMs() == 1);
  assert(game.tap(x, y) && game.score == 3);
  game.advance(1);
  assert(game.finished && game.remainingMs() == 0);
  assert(!game.tap(x, y) && game.score == 3);
  game.advance(UINT32_MAX);
  assert(game.finished && game.remainingMs() == 0);
}

static void switching_modes_resets_state_without_touching_other_games() {
  Game game;
  game.start(GameKind::Agility);
  assert(game.tap(game.targetX(), game.targetY()));
  game.advance(UINT32_MAX);
  Game other = game;
  game.start(GameKind::Strength);
  assert(game.kind == GameKind::Strength && game.remainingMs() == 10000);
  assert(game.score == 0 && game.misses() == 0 && !game.finished);
  assert(game.tap(game.targetX(), game.targetY()));
  game.start(GameKind::Agility);
  assert(game.kind == GameKind::Agility && game.remainingMs() > 0);
  assert(game.score == 0 && game.misses() == 0 && !game.finished);
  assert(game.tap(game.targetX(), game.targetY()));
  assert(other.finished && other.misses() == 3 && other.score == 1);
}

int main() {
  agility_moves_and_hits_the_ball();
  agility_gives_the_player_time_to_react();
  agility_finishes_after_three_drops();
  agility_has_frame_independent_motion_and_bounded_catch_up();
  agility_score_saturates_without_ending_play();
  strength_counts_timed_hits_on_the_bag();
  switching_modes_resets_state_without_touching_other_games();
  puts("pet games tests passed");
}
