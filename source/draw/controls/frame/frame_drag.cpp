#include "frame_drag.h"

#include "draw/controls/frame.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {

PointerShape GetResizeShape(uint8_t edges) {
  const bool left = edges & kEdgeLeft, right = edges & kEdgeRight;
  const bool top = edges & kEdgeTop, bottom = edges & kEdgeBottom;
  if ((left && top) || (right && bottom)) {
    return PointerShape::kResizeNwse;
  }
  if ((right && top) || (left && bottom)) {
    return PointerShape::kResizeNesw;
  }
  if (left || right) {
    return PointerShape::kResizeHorizontal;
  }
  if (top || bottom) {
    return PointerShape::kResizeVertical;
  }
  return PointerShape::kArrow;
}

FrameDrag::FrameDrag(const Frame &frame, Point cursor)
    : start_cursor_(cursor), start_position_(frame.GetPosition()),
      start_size_(frame.GetSize()) {}

Rectangle MoveDrag::GetBounds(const Frame &frame, Point cursor) const {
  return MakeRect(GetStartPosition() + (cursor - GetStartCursor()),
                  frame.GetSize());
}

ResizeDrag::ResizeDrag(const Frame &frame, Point cursor, uint8_t edges)
    : FrameDrag(frame, cursor), edges_(edges) {}

Rectangle ResizeDrag::GetBounds(const Frame & /*frame*/, Point cursor) const {
  const int dx = cursor.x - GetStartCursor().x;
  const int dy = cursor.y - GetStartCursor().y;
  const Size min = Frame::GetMinimumSize();

  int left = GetStartPosition().x, top = GetStartPosition().y;
  int right = left + GetStartSize().width;
  int bottom = top + GetStartSize().height;

  if (edges_ & kEdgeLeft) {
    left = std::min(left + dx, right - min.width);
  } else if (edges_ & kEdgeRight) {
    right = std::max(right + dx, left + min.width);
  }
  if (edges_ & kEdgeTop) {
    top = std::min(top + dy, bottom - min.height);
  } else if (edges_ & kEdgeBottom) {
    bottom = std::max(bottom + dy, top + min.height);
  }

  return MakeRect(left, top, right - left, bottom - top);
}

} // namespace NC::Winland::Draw::Controls
