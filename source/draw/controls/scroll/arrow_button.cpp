#include "arrow_button.h"

namespace NC::Winland::Draw::Controls {
namespace {

constexpr int kArrowDepth = 4; // 7 px across

} // namespace

void ArrowButton::DrawLabel(Canvas &cv, Color const &color,
                            Rectangle const &area) {
  const int center_x = area.x + (area.width - 1) / 2;
  const int center_y = area.y + (area.height - 1) / 2;
  const bool vertical =
      direction_ == ArrowDirection::kUp || direction_ == ArrowDirection::kDown;
  DrawArrow(cv, color, vertical ? center_x : center_y,
            (vertical ? center_y : center_x) - (kArrowDepth - 1) / 2,
            kArrowDepth, direction_);
}

} // namespace NC::Winland::Draw::Controls
