#include "scroll_area.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {

std::optional<ScrollContainer::Extent>
ScrollArea::Measure(Size viewport) const {
  // What shows now always counts, so the children never have to move just
  // because one of them did.
  int left = 0, top = 0;
  int right = viewport.width, bottom = viewport.height;
  for (const Control *child : GetChildren()) {
    if (IsBar(*child) || !child->IsVisible()) {
      continue;
    }
    if (child->FillsParent()) {
      return std::nullopt;
    }
    const Point position = child->GetPosition();
    const Size size = child->GetSize();
    left = std::min<int>(left, position.x);
    top = std::min<int>(top, position.y);
    right = std::max(right, position.x + size.width);
    bottom = std::max(bottom, position.y + size.height);
  }
  return Extent{.x = {right - left, -left}, .y = {bottom - top, -top}};
}

void ScrollArea::OnLaidOut() {
  scrolled_x_ = GetHorizontalBar().GetValue();
  scrolled_y_ = GetVerticalBar().GetValue();
}

void ScrollArea::OnScrolled() {
  const int dx = scrolled_x_ - GetHorizontalBar().GetValue();
  const int dy = scrolled_y_ - GetVerticalBar().GetValue();
  OnLaidOut();
  // The hidden ones too, so they come back where they were among the others.
  for (Control *child : GetChildren()) {
    if (!IsBar(*child) && !child->FillsParent()) {
      child->SetPosition(child->GetPosition() + MakePoint(dx, dy));
    }
  }
}

} // namespace NC::Winland::Draw::Controls
