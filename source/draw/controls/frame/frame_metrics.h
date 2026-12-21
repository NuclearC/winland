#ifndef WINLAND_DRAW_CONTROLS_FRAME_FRAME_METRICS_H_
#define WINLAND_DRAW_CONTROLS_FRAME_FRAME_METRICS_H_

#include "draw/controls/frame/frame_flags.h"
#include "draw/controls/geometry.h"

#include <cstdint>

namespace NC::Winland::Draw::Controls {

// Where the parts of a frame are, given its flags, size and whether it is
// maximized: it then has no border. Positions are relative to the frame's
// top-left corner, sizes in pixels.
class FrameMetrics {
public:
  // Thickness of the sizing border, counting the 1px line on each side.
  // The band between those lines is kBorderWidth - 2 wide.
  static constexpr int kBorderWidth = 4;

  // Height of the caption fill. The 1px black line under it is not included.
  static constexpr int kCaptionHeight = 18;

  // Length of each resize corner, measured from the frame's outer edge to
  // the notch (inclusive). The notch is a 1px black line across the border
  // band. By default it lines up with the line under the caption.
  static constexpr int kCornerSize = kBorderWidth + kCaptionHeight + 1;

  // The thick border of a modal frame that isn't resizable, and so has no
  // notches: at the top, and at the left, right and bottom.
  static constexpr int kModalTopWidth = 5;
  static constexpr int kModalSideWidth = 6;

  static_assert(kBorderWidth >= 2, "border needs room for both lines");

  FrameMetrics(FrameFlags flags, Size size, bool maximized)
      : flags_(flags), size_(size), maximized_(maximized) {}

  // ---- Border --------------------------------------------------------------

  // The thick border, rather than the 1px outline: the sizing border, or a
  // modal frame's (which can't be dragged).
  bool HasThickBorder() const;
  // Thickness of whatever surrounds the caption and client area, at the top:
  // the thick border or the outline. 0 if maximized.
  int GetTopInset() const;
  // The same at the left, right and bottom.
  int GetSideInset() const;
  // What the border surrounds: the caption and the client area.
  Rectangle GetInside() const;

  // Which edges of the sizing border `p` is on, as FrameEdge bits; kEdgeNone
  // off the border, if not resizable, or if maximized.
  uint8_t EdgesAt(Point p) const;

  // ---- Caption -------------------------------------------------------------

  // The caption bar, without the line under it.
  Rectangle GetCaption() const;

  // The system menu box: a square the height of the caption, at its left end,
  // plus the line on its right.
  Rectangle GetSystemBox() const;

  // The caption button that is `index`th from the right. The buttons'
  // outlines lie on the black lines around the caption, and on each other
  // between two buttons, so only the faces (and one line each) add to the
  // caption: they take kCaptionPartWidth of it.
  Rectangle GetCaptionButton(int index) const;

  // What the system menu box or a caption button takes from the caption: its
  // square and the line next to it.
  static constexpr int kCaptionPartWidth = kCaptionHeight + 1;

  // Where the system menu opens: its outline on the line under the caption,
  // its left edge on the line left of the caption.
  Point GetSystemMenuPosition() const;

  // ---- Client area ---------------------------------------------------------

  // Inside the border, below the caption.
  Rectangle GetClientArea() const;
  // The frame size whose client area is `client`.
  Size GetSizeForClient(Size client) const;

private:
  // Has the thick border, but not for resizing.
  bool HasModalBorder() const;
  // From the top of the frame to the client area.
  int GetClientTop() const;

  FrameFlags flags_;
  Size size_;
  bool maximized_;
};

} // namespace NC::Winland::Draw::Controls

#endif
