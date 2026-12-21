#include "scroll_bar.h"

#include "draw/controls/painting.h"
#include "draw/theme.h"

#include <algorithm>
#include <cstdint>

namespace NC::Winland::Draw::Controls {
namespace {

// How many lines one step of the mouse wheel scrolls.
constexpr int kLinesPerStep = 3;

} // namespace

ScrollBar::ScrollBar(Orientation orientation)
    : orientation_(orientation),
      back_button_(IsVertical() ? ArrowDirection::kUp : ArrowDirection::kLeft),
      forward_button_(IsVertical() ? ArrowDirection::kDown
                                   : ArrowDirection::kRight) {
  back_button_.SetParent(this);
  forward_button_.SetParent(this);
  back_button_.SetOnClick(std::bind_front(&ScrollBar::ScrollLineBack, this));
  forward_button_.SetOnClick(
      std::bind_front(&ScrollBar::ScrollLineForward, this));
  SetRange(0, 0);
}

// ---- Range -----------------------------------------------------------------

void ScrollBar::SetRange(int total, int page) {
  const ScrollRange before = range_;
  range_.SetLengths(total, page);
  back_button_.SetEnabled(CanScroll());
  forward_button_.SetEnabled(CanScroll());
  if (range_ != before) {
    RequestRedraw();
  }
}

void ScrollBar::SetValue(int value) {
  const ScrollRange before = range_;
  range_.SetValue(value);
  if (range_ != before) {
    RequestRedraw();
  }
}

// ---- Scrolling -------------------------------------------------------------

void ScrollBar::ScrollTo(int value) {
  const int before = GetValue();
  SetValue(value);
  if (GetValue() != before && on_scroll_) {
    on_scroll_(GetValue());
  }
}

bool ScrollBar::ScrollBySteps(double steps) {
  if (steps == 0 || !CanScroll()) {
    return false;
  }
  wheel_rest_ += steps * kLinesPerStep * line_step_;
  const int distance = static_cast<int>(wheel_rest_);
  wheel_rest_ -= distance;
  ScrollBy(distance);
  return true;
}

void ScrollBar::ScrollPage(int direction) {
  // A line less than a page, so there is something left to go by.
  const int page = std::max(line_step_, range_.GetPage() - line_step_);
  ScrollBy(direction * page);
}

void ScrollBar::DragThumbTo(int start) {
  const auto thumb = GetThumb();
  if (!thumb) {
    return;
  }
  const Span track = GetTrack();
  const int room = track.length - thumb->length;
  if (room <= 0) {
    return;
  }
  const auto offset =
      static_cast<std::int64_t>(std::clamp(start - track.start, 0, room));
  ScrollTo(static_cast<int>((offset * range_.GetMax() + room / 2) / room));
}

void ScrollBar::EndDrag() {
  if (thumb_grab_) {
    thumb_grab_.reset();
    if (on_drag_end_) {
      on_drag_end_();
    }
  }
}

// ---- Layout ----------------------------------------------------------------

int ScrollBar::GetLength() const {
  return IsVertical() ? GetSize().height : GetSize().width;
}

int ScrollBar::GetPositionAlong(Point cursor) const {
  const Point abs = GetAbsolutePosition();
  return IsVertical() ? cursor.y - abs.y : cursor.x - abs.x;
}

Rectangle ScrollBar::GetPart(Span span) const {
  return IsVertical() ? MakeRect(0, span.start, GetSize().width, span.length)
                      : MakeRect(span.start, 0, span.length, GetSize().height);
}

int ScrollBar::GetArrowLength() const {
  // Square, or as long as there is room for both.
  const int thickness = IsVertical() ? GetSize().width : GetSize().height;
  return std::min(thickness, (GetLength() + 1) / 2);
}

ScrollBar::Span ScrollBar::GetTrack() const {
  const int start = GetArrowLength() - 1;
  return {start, std::max(0, GetLength() - 2 * start)};
}

std::optional<ScrollBar::Span> ScrollBar::GetThumb() const {
  const Span track = GetTrack();
  const int length = GetArrowLength();
  const int room = track.length - length;
  if (!CanScroll() || room < 0) {
    return std::nullopt;
  }
  const auto offset =
      static_cast<std::int64_t>(room) * GetValue() / range_.GetMax();
  return Span{track.start + static_cast<int>(offset), length};
}

void ScrollBar::OnResized() {
  const int length = GetArrowLength();
  back_button_.SetBounds(GetPart({0, length}));
  forward_button_.SetBounds(GetPart({GetLength() - length, length}));
}

// ---- Input -----------------------------------------------------------------

bool ScrollBar::OnMotion(const Input &input) {
  if (thumb_grab_) {
    DragThumbTo(GetPositionAlong(input.cursor) - *thumb_grab_);
  }
  return true;
}

bool ScrollBar::OnButton(const Input &input) {
  if (!input.IsLeftButton()) {
    return true;
  }
  if (input.IsRelease()) {
    if (thumb_grab_) {
      ReleasePointer();
      EndDrag();
    }
    return true;
  }
  const auto thumb = GetThumb();
  if (thumb_grab_ || !thumb) {
    return true;
  }

  const int at = GetPositionAlong(input.cursor);
  if (at < thumb->start) {
    ScrollPage(-1);
  } else if (at >= thumb->start + thumb->length) {
    ScrollPage(1);
  } else {
    thumb_grab_ = at - thumb->start;
    CapturePointer();
  }
  return true;
}

bool ScrollBar::OnScroll(const Input &input) {
  if (thumb_grab_) {
    return true; // the thumb stays with the pointer
  }
  const auto &scroll = input.args.scroll;
  const bool use_dx = !IsVertical() && scroll.dx != 0;
  return ScrollBySteps(use_dx ? scroll.dx : scroll.dy);
}

// ---- Drawing ---------------------------------------------------------------

void ScrollBar::Draw(Canvas &cv) {
  const Rectangle bounds = GetAbsoluteBounds();
  cv.FillRect(Theme::Get().scroll_track, bounds);
  cv.StrokeRect(Theme::Get().line, bounds);
  // The buttons draw themselves.
  if (const auto thumb = GetThumb()) {
    DrawButtonBox(cv, ToCanvas(GetPart(*thumb)), Bevel::kRaised);
  }
}

} // namespace NC::Winland::Draw::Controls
