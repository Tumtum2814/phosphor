#pragma once

namespace touch349 {
struct Point { int x; int y; };

// A 180-degree rotation is its own inverse: output pixels sample the reversed source,
// and touch coordinates are mapped back through the same transform.
inline Point sourceForOutput(int x, int y, int width, int height, bool rotate180)
{
  return rotate180 ? Point{width - 1 - x, height - 1 - y} : Point{x, y};
}
inline Point touchToLogical(int x, int y, int width, int height, bool rotate180)
{
  return sourceForOutput(x, y, width, height, rotate180);
}
} // namespace touch349
