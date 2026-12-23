#include "drag_outline.h"

#include "draw/controls/frame/frame_metrics.h"
#include "draw/theme.h"

namespace NC::Winland::Draw::Controls {
namespace {

// As thick as the sizing border.
constexpr int kThickness = FrameMetrics::kBorderWidth;

} // namespace

DragOutline::DragOutline(Control &root, std::optional<Rectangle> clip)
    : clip_(clip) {
  for (Side &side : sides_) {
    // First, so that the root isn't redrawn for it.
    side.SetSurface(root.CreateSurface());
    side.SetParent(&root);
  }
}

DragOutline::~DragOutline() {
  for (Side &side : sides_) {
    side.SetVisible(false); // asks for a frame without it
  }
}

void DragOutline::SetBounds(Rectangle const &bounds) {
  bounds_ = bounds;
  const int x = bounds.x, y = bounds.y;
  const int width = bounds.width, height = bounds.height;
  const int inner = height - 2 * kThickness;

  auto &[top, bottom, left, right] = sides_;
  PlaceSide(top, MakeRect(x, y, width, kThickness));
  PlaceSide(bottom, MakeRect(x, y + height - kThickness, width, kThickness));
  PlaceSide(left, MakeRect(x, y + kThickness, kThickness, inner));
  PlaceSide(right, MakeRect(x + width - kThickness, y + kThickness, kThickness,
                            inner));
}

void DragOutline::PlaceSide(Side &side, Rectangle const &area) {
  if (!clip_) {
    side.SetBounds(area);
    return;
  }
  side.SetBounds(Intersect(area, *clip_));
  side.RequestRedraw(); // another part of it may show at the same size
}

void DragOutline::Side::Draw(Canvas &cv) {
  // Light between dark lines, to show on any background. What is inside the
  // outline is clipped away.
  const Theme &theme = Theme::Get();
  const Rectangle &bounds = outline_.GetBounds();
  cv.FillRect(theme.line, bounds);
  cv.FillRect(theme.bevel_light, Inset(bounds, 1));
  cv.FillRect(theme.line, Inset(bounds, kThickness - 1));
}

} // namespace NC::Winland::Draw::Controls
