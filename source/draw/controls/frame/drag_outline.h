#ifndef WINLAND_DRAW_CONTROLS_FRAME_DRAG_OUTLINE_H_
#define WINLAND_DRAW_CONTROLS_FRAME_DRAG_OUTLINE_H_

#include "draw/controls/control.h"
#include "draw/controls/geometry.h"

#include <array>
#include <optional>

namespace NC::Winland::Draw::Controls {

// The rectangle that shows where a frame would go while it is dragged, if the
// frame itself stays put until the end (Theme::drag_full_windows). It shows
// above everything in the tree until destroyed.
//
// Each side is a control with a surface of its own, if the tree has those, so
// that moving the outline draws nothing, or thin strips at most. Otherwise it
// is drawn along with the root.
class DragOutline {
public:
  // Shows nothing until SetBounds, and then only what is inside `clip` (canvas
  // coordinates), if there is one.
  DragOutline(Control &root, std::optional<Rectangle> clip);
  DragOutline(const DragOutline &) = delete;
  DragOutline &operator=(const DragOutline &) = delete;
  ~DragOutline();

  // The outer edges, in canvas coordinates.
  void SetBounds(Rectangle const &bounds);
  Rectangle const &GetBounds() const { return bounds_; }

private:
  // Draws the part of the outline inside its own bounds.
  class Side : public Control {
  public:
    explicit Side(const DragOutline &outline) : outline_(outline) {}

  protected:
    void Draw(Canvas &cv) override;

  private:
    const DragOutline &outline_;
  };

  // Shows the side at `area`, as far as the clip allows.
  void PlaceSide(Side &side, Rectangle const &area);

  std::optional<Rectangle> clip_;
  Rectangle bounds_{0, 0, 0, 0};
  std::array<Side, 4> sides_{Side(*this), Side(*this), Side(*this),
                             Side(*this)};
};

} // namespace NC::Winland::Draw::Controls

#endif
