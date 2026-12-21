#include "scroll_container.h"

#include "draw/theme.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {
namespace {

// How much room a bar takes: all of it but the outline along the edge.
constexpr int kBarThickness = ScrollBar::kThickness - 1;

// How far to scroll for what is at `start` to show in a view at `view_start`.
// Its start goes first if it is too long; nothing if it fills the view anyway.
int GetDistanceToShow(int start, int length, int view_start, int view_length) {
  const int before = start - view_start;
  const int after = before + length - view_length;
  if (before < 0) {
    return after >= 0 ? 0 : before;
  }
  return after > 0 ? std::min(before, after) : 0;
}

} // namespace

ScrollContainer::ScrollContainer()
    : horizontal_(ScrollBar::Orientation::kHorizontal),
      vertical_(ScrollBar::Orientation::kVertical) {
  for (ScrollBar *bar : {&horizontal_, &vertical_}) {
    bar->SetParent(this);
    bar->SetVisible(false);
    bar->SetOnScroll(std::bind_front(&ScrollContainer::OnBarScrolled, this));
    bar->SetOnDragEnd([this] { Layout(); });
  }
}

// ---- Layout ----------------------------------------------------------------

void ScrollContainer::Layout() {
  const Size size = GetSize();
  if (updating_ || size.width == 0 || size.height == 0) {
    return;
  }
  updating_ = true;

  // Each bar takes room from the rest, which may then need the other one.
  constexpr int kBar = kBarThickness;
  bool has_horizontal = false, has_vertical = false;
  Size viewport;
  Extent extent;
  while (true) {
    viewport = MakeSize(size.width - (has_vertical ? kBar : 0),
                        size.height - (has_horizontal ? kBar : 0));
    extent = Measure(viewport).value_or(Extent{});
    const bool add_horizontal =
        !has_horizontal && extent.x.total > viewport.width;
    const bool add_vertical = !has_vertical && extent.y.total > viewport.height;
    if (!add_horizontal && !add_vertical) {
      break;
    }
    has_horizontal = has_horizontal || add_horizontal;
    has_vertical = has_vertical || add_vertical;
  }

  // The bars' outlines stick out a pixel, where this control cuts them off:
  // whatever is around it has a line there already. With both bars, each runs
  // that pixel into the corner, so they share its left and top line.
  horizontal_.SetVisible(has_horizontal);
  horizontal_.SetBounds(MakePoint(-1, size.height - kBar),
                        MakeSize(viewport.width + 2, ScrollBar::kThickness));
  horizontal_.SetRange(extent.x.total, viewport.width);
  horizontal_.SetValue(extent.x.value);
  vertical_.SetVisible(has_vertical);
  vertical_.SetBounds(MakePoint(size.width - kBar, -1),
                      MakeSize(ScrollBar::kThickness, viewport.height + 2));
  vertical_.SetRange(extent.y.total, viewport.height);
  vertical_.SetValue(extent.y.value);

  const bool viewport_changed = viewport != viewport_;
  viewport_ = viewport;
  OnLaidOut();
  if (viewport_changed) {
    RequestRedraw(); // the corner may have come or gone
    NotifyChildrenResized();
  }
  updating_ = false;

  if (viewport_changed && on_viewport_changed_) {
    on_viewport_changed_();
  }
}

std::optional<Rectangle>
ScrollContainer::GetChildClip(const Control &child) const {
  if (IsBar(child)) {
    return std::nullopt;
  }
  return MakeRect(GetAbsolutePosition(), viewport_);
}

// ---- Scrolling -------------------------------------------------------------

void ScrollContainer::OnBarScrolled(int /*value*/) {
  updating_ = true;
  OnScrolled();
  updating_ = false;
  // Measure again, so the bars are as if the children had been put where
  // they are now: they go when nothing sticks out any more. Not while the
  // thumb is dragged, or it would jump under the pointer: that waits for
  // the release.
  if (!horizontal_.IsDragging() && !vertical_.IsDragging()) {
    Layout();
  }
}

bool ScrollContainer::OnScroll(const Input &input) {
  const auto &scroll = input.args.scroll;
  const bool x = horizontal_.ScrollBySteps(scroll.dx);
  const bool y = vertical_.ScrollBySteps(scroll.dy);
  return x || y;
}

void ScrollContainer::OnShowArea(Rectangle const &area) {
  const Point abs = GetAbsolutePosition();
  const int x =
      GetDistanceToShow(area.x, area.width, abs.x, viewport_.width);
  const int y =
      GetDistanceToShow(area.y, area.height, abs.y, viewport_.height);
  if (x != 0) {
    horizontal_.ScrollBy(x);
  }
  if (y != 0) {
    vertical_.ScrollBy(y);
  }
}

// ---- Drawing ---------------------------------------------------------------

void ScrollContainer::Draw(Canvas &cv) {
  if (horizontal_.IsVisible() && vertical_.IsVisible()) {
    const Point abs = GetAbsolutePosition();
    // Inside the bars' outlines, which run a pixel into it.
    cv.FillRect(Theme::Get().face,
                MakeRect(abs.x + viewport_.width + 1,
                         abs.y + viewport_.height + 1,
                         kBarThickness - 1, kBarThickness - 1));
  }
}

} // namespace NC::Winland::Draw::Controls
