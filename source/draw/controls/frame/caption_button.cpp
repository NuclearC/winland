#include "caption_button.h"

#include "draw/controls/painting.h"

namespace NC::Winland::Draw::Controls {
namespace {

constexpr int kArrowHeight = 4;        // 7 px wide
constexpr int kRestoreArrowHeight = 4; // 7 px wide, as the others

} // namespace

void CaptionButton::SetGlyph(Glyph glyph) { SetAndRedraw(glyph_, glyph); }

void CaptionButton::DrawLabel(Canvas &cv, Color const &color,
                              Rectangle const &area) {
  const int cx = area.x + (area.width - 1) / 2;
  const int cy = area.y + area.height / 2;

  switch (glyph_) {
  case Glyph::kMinimize:
    DrawArrow(cv, color, cx, cy - kArrowHeight / 2, kArrowHeight,
              ArrowDirection::kDown);
    break;
  case Glyph::kMaximize:
    DrawArrow(cv, color, cx, cy - kArrowHeight / 2, kArrowHeight,
              ArrowDirection::kUp);
    break;
  case Glyph::kRestore: {
    // Up arrow over down arrow, a row apart.
    const int top = cy - kRestoreArrowHeight - 1;
    DrawArrow(cv, color, cx, top, kRestoreArrowHeight, ArrowDirection::kUp);
    DrawArrow(cv, color, cx, top + kRestoreArrowHeight + 2, kRestoreArrowHeight,
              ArrowDirection::kDown);
    break;
  }
  }
}

} // namespace NC::Winland::Draw::Controls
