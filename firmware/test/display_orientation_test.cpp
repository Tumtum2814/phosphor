#include "../src/boards/touch349/DisplayOrientation.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main()
{
  using touch349::Point;
  const Point normal = touch349::sourceForOutput(0, 0, 640, 172, false);
  assert(normal.x == 0 && normal.y == 0);
  const Point first = touch349::sourceForOutput(0, 0, 640, 172, true);
  assert(first.x == 639 && first.y == 171);
  const Point last = touch349::sourceForOutput(639, 171, 640, 172, true);
  assert(last.x == 0 && last.y == 0);
  const Point touch = touch349::touchToLogical(0, 0, 640, 172, true);
  assert(touch.x == 639 && touch.y == 171);
  for (Point p : {Point{0, 0}, Point{639, 171}, Point{172, 91}, Point{320, 86}}) {
    const Point logical = touch349::touchToLogical(p.x, p.y, 640, 172, true);
    const Point source = touch349::sourceForOutput(logical.x, logical.y, 640, 172, true);
    assert(source.x == p.x && source.y == p.y);
  }
  std::puts("Touch349 180-degree display/touch mapping passed");
}
