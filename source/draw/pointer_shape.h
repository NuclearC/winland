#ifndef WINLAND_DRAW_POINTER_SHAPE_H_
#define WINLAND_DRAW_POINTER_SHAPE_H_

namespace NC::Winland::Draw {

// What the mouse pointer looks like. The pictures come from the system's
// cursor theme.
enum class PointerShape {
  kArrow,
  // Double arrows, for what can be dragged that way.
  kResizeHorizontal,
  kResizeVertical,
  kResizeNwse, // top left to bottom right
  kResizeNesw, // top right to bottom left
  kText,       // an I-beam, over text that can be edited or selected
};

} // namespace NC::Winland::Draw

#endif
