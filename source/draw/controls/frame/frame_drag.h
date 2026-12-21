#ifndef WINLAND_DRAW_CONTROLS_FRAME_FRAME_DRAG_H_
#define WINLAND_DRAW_CONTROLS_FRAME_FRAME_DRAG_H_

#include "draw/controls/geometry.h"
#include "draw/pointer_shape.h"

#include <cstdint>

namespace NC::Winland::Draw::Controls {

class Frame;

// The pointer for resizing `edges` (FrameEdge bits). An arrow for none.
PointerShape GetResizeShape(uint8_t edges);

// A frame following the pointer, from where both were when it started. The
// derived classes decide what following means.
class FrameDrag {
public:
  // `cursor` is in canvas coordinates, here and below.
  FrameDrag(const Frame &frame, Point cursor);
  FrameDrag(const FrameDrag &) = delete;
  FrameDrag &operator=(const FrameDrag &) = delete;
  virtual ~FrameDrag() = default;

  // Puts `frame` where it belongs with the pointer at `cursor`. The frame's
  // callbacks may end the drag, and so destroy this: change the frame last.
  virtual void Update(Frame &frame, Point cursor) const = 0;

  // What the pointer looks like meanwhile.
  virtual PointerShape GetPointerShape() const { return PointerShape::kArrow; }

protected:
  Point GetStartCursor() const { return start_cursor_; }
  Point GetStartPosition() const { return start_position_; }
  Size GetStartSize() const { return start_size_; }

private:
  Point start_cursor_;
  Point start_position_;
  Size start_size_;
};

// Moves the whole frame along.
class MoveDrag : public FrameDrag {
public:
  using FrameDrag::FrameDrag;
  void Update(Frame &frame, Point cursor) const override;
};

// Moves some of the frame's edges, keeping the opposite ones in place and the
// size at least the minimum.
class ResizeDrag : public FrameDrag {
public:
  // `edges` are FrameEdge bits.
  ResizeDrag(const Frame &frame, Point cursor, uint8_t edges);
  void Update(Frame &frame, Point cursor) const override;
  PointerShape GetPointerShape() const override {
    return GetResizeShape(edges_);
  }

private:
  uint8_t edges_;
};

} // namespace NC::Winland::Draw::Controls

#endif
