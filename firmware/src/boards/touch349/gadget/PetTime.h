#pragma once
#include <stdint.h>
namespace pet {
// Phosphor supplies local RTC fields. Convert without the host TZ or DST.
inline uint32_t civilSeconds(int y, int m, int d, int h, int min, int s) {
  if (y < 2024 || y > 2099 || m < 1 || m > 12 || d < 1 ||
      h < 0 || h > 23 || min < 0 || min > 59 || s < 0 || s > 59) return 0;
  const unsigned monthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (unsigned(d) > monthDays[m-1] + (m == 2 && y % 4 == 0)) return 0;
  uint32_t days = 19723; // days from 1970-01-01 through 2023-12-31
  for (int year = 2024; year < y; ++year) days += 365 + (year % 4 == 0);
  for (int month = 1; month < m; ++month) days += monthDays[month-1] + (month == 2 && y % 4 == 0);
  return (days + d - 1) * 86400u + h * 3600u + min * 60u + s;
}
inline uint32_t awayMilliseconds(uint32_t seen, uint32_t now, uint32_t liveMs = 0) {
  if (!seen || now <= seen) return 0;
  const uint64_t diff = uint64_t(now-seen) * 1000;
  const uint64_t away = diff > liveMs ? diff-liveMs : 0;
  constexpr uint32_t cap = 14u * 86400000;
  return away > cap ? cap : uint32_t(away);
}
}
