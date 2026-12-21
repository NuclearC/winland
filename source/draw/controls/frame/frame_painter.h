#ifndef WINLAND_DRAW_CONTROLS_FRAME_FRAME_PAINTER_H_
#define WINLAND_DRAW_CONTROLS_FRAME_FRAME_PAINTER_H_

#include "draw/canvas.h"
#include "draw/controls/frame/frame_flags.h"
#include "draw/controls/geometry.h"

namespace NC::Winland::Draw::Controls {

// Draws a frame's own pixels: border, caption bar and empty client area. Not
// the caption's text, which the frame draws over them.
class FramePainter {
public:
  FramePainter(FrameFlags flags, bool active, bool maximized)
      : flags_(flags), active_(active), maximized_(maximized) {}

  // Fills the whole of `bounds` (canvas coordinates).
  void Draw(Canvas &cv, Rectangle const &bounds) const;

  // Depends on whether the frame is active, as the caption does.
  Color const &GetCaptionTextColor() const;

private:
  // Draws the thick sizing border along the edges of `bounds`. Should be at
  // least 2 * FrameMetrics::kCornerSize in each dimension.
  // `top` is its thickness at the top, `side` at the left, right and bottom.
  void DrawThickBorder(Canvas &cv, Rectangle const &bounds, int top,
                       int side) const;
  // Draws the resize corner notches over the border's band.
  void DrawNotches(Canvas &cv, Rectangle const &bounds) const;
  // Draws the caption, the line under it, and the client area, filling
  // `area` (what is inside the border).
  void DrawContent(Canvas &cv, Rectangle const &area) const;

  Color const &GetCaptionColor() const;

  FrameFlags flags_;
  bool active_;
  bool maximized_; // no border
};

} // namespace NC::Winland::Draw::Controls

#endif
