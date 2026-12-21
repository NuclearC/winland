#include "painting.h"

#include "draw/controls/geometry.h"
#include "draw/theme.h"

#include <cstddef>
#include <iterator>
#include <vector>

namespace NC::Winland::Draw::Controls {

namespace {

enum class Corner { kTopLeft, kBottomRight };

// Fills the two sides of `rect` that meet in `corner`, `thickness` (1 or 2)
// pixels wide, inside it. Draw the bottom right after the top left: they then
// meet diagonally.
void FillSides(Canvas &cv, Color const &color, Rectangle const &rect,
               Corner corner, int thickness) {
  Rectangle sides[4];
  int count = 0;
  for (int inset = 0; inset < thickness; ++inset) {
    const Rectangle ring = Inset(rect, inset);
    const bool far = corner == Corner::kBottomRight;
    const int x = far ? ring.x + ring.width - 1 : ring.x;
    const int y = far ? ring.y + ring.height - 1 : ring.y;
    sides[count++] = MakeRect(ring.x, y, ring.width, 1);
    sides[count++] = MakeRect(x, ring.y, 1, ring.height);
  }
  cv.FillRects(color, sides, count);
}

// A bevel with a light side `light` pixels wide. Sunken ones are all alike.
void DrawBevel(Canvas &cv, Rectangle const &rect, Bevel bevel, int light) {
  const Theme &theme = Theme::Get();
  if (bevel == Bevel::kSunken) {
    FillSides(cv, theme.bevel_dark, rect, Corner::kTopLeft, 1);
    return;
  }
  FillSides(cv, theme.bevel_light, rect, Corner::kTopLeft, light);
  FillSides(cv, theme.bevel_dark, rect, Corner::kBottomRight, 2);
}

} // namespace

void DrawButtonBox(Canvas &cv, Rectangle const &bounds, Bevel bevel) {
  const Rectangle face = Inset(bounds, 1);
  cv.StrokeRect(Theme::Get().line, bounds);
  cv.FillRect(Theme::Get().face, face);
  DrawBevel(cv, face, bevel, 1);
}

void DrawPushButtonBox(Canvas &cv, Rectangle const &bounds, Bevel bevel,
                       bool focused) {
  const int outline = focused ? 2 : 1;
  const int right = bounds.x + bounds.width - outline;
  const int bottom = bounds.y + bounds.height - outline;
  // Each side a pixel short at both ends: that leaves out the corners.
  const Rectangle sides[] = {
      MakeRect(bounds.x + 1, bounds.y, bounds.width - 2, outline),
      MakeRect(bounds.x + 1, bottom, bounds.width - 2, outline),
      MakeRect(bounds.x, bounds.y + 1, outline, bounds.height - 2),
      MakeRect(right, bounds.y + 1, outline, bounds.height - 2),
  };
  cv.FillRects(Theme::Get().line, sides, std::size(sides));

  const Rectangle face = Inset(bounds, outline);
  cv.FillRect(Theme::Get().face, face);
  DrawBevel(cv, face, bevel, 2);
}

void DrawField(Canvas &cv, Rectangle const &bounds, bool enabled,
               bool outlined) {
  const Theme &theme = Theme::Get();
  cv.FillRect(enabled ? theme.window : theme.face, bounds);
  if (outlined) {
    cv.StrokeRect(theme.line, bounds);
  }
}

void DrawCentered(Canvas &cv, Buffer const &picture, Rectangle const &area) {
  const Rectangle place =
      CenterIn(area, picture.GetWidth(), picture.GetHeight());
  cv.DrawBuffer(picture, place.x, place.y);
}

void DrawFocusRect(Canvas &cv, Color const &color, Rectangle const &rect) {
  if (rect.width == 0 || rect.height == 0) {
    return;
  }
  const int right = rect.width - 1, bottom = rect.height - 1;
  std::vector<Rectangle> dots;
  dots.reserve(static_cast<std::size_t>(rect.width + rect.height));
  const auto dot = [&](int x, int y) {
    // Like a chessboard, so the dots go on evenly around the corners.
    if ((x + y) % 2 == 0) {
      dots.push_back(MakeRect(rect.x + x, rect.y + y, 1, 1));
    }
  };
  for (int x = 0; x <= right; ++x) {
    dot(x, 0);
    dot(x, bottom);
  }
  for (int y = 1; y < bottom; ++y) {
    dot(0, y);
    dot(right, y);
  }
  cv.FillRects(color, dots.data(), static_cast<int>(dots.size()));
}

void DrawArrow(Canvas &cv, Color const &color, int center, int start, int depth,
               ArrowDirection direction) {
  const bool point_first =
      direction == ArrowDirection::kUp || direction == ArrowDirection::kLeft;
  const bool vertical =
      direction == ArrowDirection::kUp || direction == ArrowDirection::kDown;
  for (int i = 0; i < depth; ++i) {
    const int half = point_first ? i : depth - 1 - i;
    const int across = center - half, length = 2 * half + 1;
    cv.FillRect(color, vertical ? MakeRect(across, start + i, length, 1)
                                : MakeRect(start + i, across, 1, length));
  }
}

} // namespace NC::Winland::Draw::Controls
