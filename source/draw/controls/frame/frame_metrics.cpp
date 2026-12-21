#include "frame_metrics.h"

namespace NC::Winland::Draw::Controls {

bool FrameMetrics::HasThickBorder() const {
  return !maximized_ && (flags_.HasAny(FrameFlag::kResizable) ||
                         flags_.HasAny(FrameFlag::kModal));
}

bool FrameMetrics::HasModalBorder() const {
  return HasThickBorder() && !flags_.HasAny(FrameFlag::kResizable);
}

int FrameMetrics::GetTopInset() const {
  if (maximized_) {
    return 0;
  }
  if (HasModalBorder()) {
    return kModalTopWidth;
  }
  return HasThickBorder() ? kBorderWidth : 1;
}

int FrameMetrics::GetSideInset() const {
  return HasModalBorder() ? kModalSideWidth : GetTopInset();
}

Rectangle FrameMetrics::GetInside() const {
  const int top = GetTopInset(), side = GetSideInset();
  return MakeRect(side, top, size_.width - 2 * side,
                  size_.height - top - side);
}

uint8_t FrameMetrics::EdgesAt(Point p) const {
  if (maximized_ || !flags_.HasAny(FrameFlag::kResizable)) {
    return kEdgeNone;
  }
  const int w = size_.width, h = size_.height;

  const bool on_border = p.x < kBorderWidth || p.y < kBorderWidth ||
                         p.x >= w - kBorderWidth || p.y >= h - kBorderWidth;
  if (!on_border) {
    return kEdgeNone;
  }

  // Past a notch, the border belongs to the corner, which drags both edges
  // that meet there. Elsewhere only the edge the point is on is in reach.
  uint8_t edges = kEdgeNone;
  if (p.x < kCornerSize) {
    edges |= kEdgeLeft;
  } else if (p.x >= w - kCornerSize) {
    edges |= kEdgeRight;
  }
  if (p.y < kCornerSize) {
    edges |= kEdgeTop;
  } else if (p.y >= h - kCornerSize) {
    edges |= kEdgeBottom;
  }
  return edges;
}

Rectangle FrameMetrics::GetCaption() const {
  const Rectangle inside = GetInside();
  return MakeRect(inside.x, inside.y, inside.width, kCaptionHeight);
}

Rectangle FrameMetrics::GetSystemBox() const {
  return MakeRect(GetSideInset(), GetTopInset(), kCaptionPartWidth,
                  kCaptionHeight);
}

Rectangle FrameMetrics::GetCaptionButton(int index) const {
  // The caption's height plus a 1px outline on each side.
  const int size = kCaptionHeight + 2;
  // Just past the right outline.
  const int right = size_.width - GetSideInset() + 1;
  return MakeRect(right - size - index * kCaptionPartWidth, GetTopInset() - 1,
                  size, size);
}

Point FrameMetrics::GetSystemMenuPosition() const {
  return MakePoint(GetSideInset() - 1, GetTopInset() + kCaptionHeight);
}

int FrameMetrics::GetClientTop() const {
  return GetTopInset() + kCaptionHeight + 1;
}

Rectangle FrameMetrics::GetClientArea() const {
  const int side = GetSideInset();
  const int top = GetClientTop();
  return MakeRect(side, top, size_.width - 2 * side,
                  size_.height - top - side);
}

Size FrameMetrics::GetSizeForClient(Size client) const {
  const int side = GetSideInset();
  return MakeSize(client.width + 2 * side,
                  client.height + GetClientTop() + side);
}

} // namespace NC::Winland::Draw::Controls
