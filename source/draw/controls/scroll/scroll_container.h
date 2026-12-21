#ifndef WINLAND_DRAW_CONTROLS_SCROLL_SCROLL_CONTAINER_H_
#define WINLAND_DRAW_CONTROLS_SCROLL_SCROLL_CONTAINER_H_

#include "draw/controls/control.h"
#include "draw/controls/scroll_bar.h"

#include <functional>
#include <optional>
#include <utility>

namespace NC::Winland::Draw::Controls {

// Base of controls that scroll their children: places the bars, at the right
// and bottom edge while they are needed, and passes the mouse wheel on to
// them. The derived classes say how much there is to scroll, and move the
// children.
//
// The bars have no line of their own along the container's edges: put it right
// against one, e.g. filling a frame's client area, and it isn't doubled.
class ScrollContainer : public Control {
public:
  // For setting how far they scroll, or scrolling from code (ScrollTo).
  ScrollBar &GetHorizontalBar() { return horizontal_; }
  ScrollBar &GetVerticalBar() { return vertical_; }

  // What the bars leave. Children only show there.
  Rectangle GetContentArea() const override {
    return MakeRect(Point{0, 0}, viewport_);
  }
  // Called when that changed.
  void SetOnViewportChanged(std::function<void()> on_viewport_changed) {
    on_viewport_changed_ = std::move(on_viewport_changed);
  }

protected:
  ScrollContainer();

  struct Axis {
    int total; // the length of everything
    int value; // how far it is scrolled
  };
  struct Extent {
    Axis x, y;
  };
  // What there is to scroll, with `viewport` of it showing. None if nothing
  // should scroll. Called several times for one Layout.
  virtual std::optional<Extent> Measure(Size viewport) const = 0;
  // Called at the end of Layout.
  virtual void OnLaidOut() {}
  // Called when the user scrolled: the bars have new values. Layout follows,
  // except while a thumb is dragged: then it follows the release.
  virtual void OnScrolled() = 0;

  // Measures, and shows, hides and places the bars to match. Call it when
  // the children changed. Does nothing from inside OnLaidOut or OnScrolled,
  // so those may change the children freely.
  void Layout();

  bool IsBar(const Control &child) const {
    return &child == &horizontal_ || &child == &vertical_;
  }

  // Only the corner between the bars.
  void Draw(Canvas &cv) override;
  // Keeps the children off the bars.
  std::optional<Rectangle> GetChildClip(const Control &child) const override;
  bool OnScroll(const Input &input) override;
  void OnShowArea(Rectangle const &area) override;
  void OnResized() override { Layout(); }

private:
  void OnBarScrolled(int value);

  // Children of this, among the others.
  ScrollBar horizontal_, vertical_;
  Size viewport_{0, 0};
  std::function<void()> on_viewport_changed_;
  bool updating_ = false; // in Layout or OnScrolled
};

} // namespace NC::Winland::Draw::Controls

#endif
