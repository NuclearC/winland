#ifndef WINLAND_DRAW_CONTROLS_GEOMETRY_H_
#define WINLAND_DRAW_CONTROLS_GEOMETRY_H_

#include "draw/canvas.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace NC::Winland::Draw::Controls {

struct Point {
  int16_t x, y;

  bool operator==(const Point &) const = default;
};

struct Size {
  uint16_t width, height;

  bool operator==(const Size &) const = default;
};

// ---- Building from plain ints ----------------------------------------------
//
// Layout is worked out in ints; these save a cast per field. Negative widths
// and heights become 0.

constexpr Point MakePoint(int x, int y) {
  return {static_cast<int16_t>(x), static_cast<int16_t>(y)};
}

constexpr Size MakeSize(int width, int height) {
  return {static_cast<uint16_t>(std::max(0, width)),
          static_cast<uint16_t>(std::max(0, height))};
}

constexpr Rectangle MakeRect(int x, int y, int width, int height) {
  return {static_cast<int16_t>(x), static_cast<int16_t>(y),
          static_cast<uint16_t>(std::max(0, width)),
          static_cast<uint16_t>(std::max(0, height))};
}

constexpr Rectangle MakeRect(Point position, Size size) {
  return {position.x, position.y, size.width, size.height};
}

// ---- Operations ------------------------------------------------------------

constexpr Point operator+(Point a, Point b) {
  return MakePoint(a.x + b.x, a.y + b.y);
}

constexpr Point operator-(Point a, Point b) {
  return MakePoint(a.x - b.x, a.y - b.y);
}

// How far apart the points are horizontally or vertically, whichever is more.
inline int GetDistance(Point a, Point b) {
  return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

constexpr Point TopLeft(Rectangle const &rect) { return {rect.x, rect.y}; }

constexpr Size SizeOf(Rectangle const &rect) {
  return {rect.width, rect.height};
}

// `rect` moved by `by`.
constexpr Rectangle Offset(Rectangle const &rect, Point by) {
  return MakeRect(rect.x + by.x, rect.y + by.y, rect.width, rect.height);
}

// `rect` shrunk by `by` pixels on every side.
constexpr Rectangle Inset(Rectangle const &rect, int by) {
  return MakeRect(rect.x + by, rect.y + by, rect.width - 2 * by,
                  rect.height - 2 * by);
}

// A rectangle of this size in the middle of `area`. Sticks out evenly if it is
// bigger.
constexpr Rectangle CenterIn(Rectangle const &area, int width, int height) {
  return MakeRect(area.x + (area.width - width) / 2,
                  area.y + (area.height - height) / 2, width, height);
}

// Where both overlap; empty if they don't.
constexpr Rectangle Intersect(Rectangle const &a, Rectangle const &b) {
  const int x = std::max(a.x, b.x), y = std::max(a.y, b.y);
  return MakeRect(x, y, std::min(a.x + a.width, b.x + b.width) - x,
                  std::min(a.y + a.height, b.y + b.height) - y);
}

constexpr bool Contains(Rectangle const &rect, Point p) {
  return p.x >= rect.x && p.y >= rect.y && p.x < rect.x + rect.width &&
         p.y < rect.y + rect.height;
}

} // namespace NC::Winland::Draw::Controls

#endif
