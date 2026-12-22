#include "arrow_button.h"

#include "draw/controls/geometry.h"

namespace NC::Winland::Draw::Controls {
namespace {

constexpr int kArrowDepth = 4;  // head: 7 px across
constexpr int kShaftWidth = 3;  // the line behind the head, as in Windows NT
constexpr int kShaftLength = 3;
constexpr int kArrowLength = kArrowDepth + kShaftLength;

} // namespace

void ArrowButton::DrawLabel(Canvas &cv, Color const &color,
                            Rectangle const &area) {
  const int center_x = area.x + (area.width - 1) / 2;
  const int center_y = area.y + (area.height - 1) / 2;
  const bool vertical =
      direction_ == ArrowDirection::kUp || direction_ == ArrowDirection::kDown;
  const bool point_first =
      direction_ == ArrowDirection::kUp || direction_ == ArrowDirection::kLeft;

  // Along the arrow: the head and shaft together, centred in the button.
  const int center = vertical ? center_x : center_y;
  const int start = (vertical ? center_y : center_x) - (kArrowLength - 1) / 2;
  const int head_start = point_first ? start : start + kShaftLength;
  const int shaft_start = point_first ? start + kArrowDepth : start;
  const int shaft_across = center - kShaftWidth / 2;

  DrawArrow(cv, color, center, head_start, kArrowDepth, direction_);
  cv.FillRect(color,
              vertical
                  ? MakeRect(shaft_across, shaft_start, kShaftWidth, kShaftLength)
                  : MakeRect(shaft_start, shaft_across, kShaftLength,
                             kShaftWidth));
}

} // namespace NC::Winland::Draw::Controls
