#ifndef WINLAND_DRAW_CONTROLS_SCROLL_AREA_H_
#define WINLAND_DRAW_CONTROLS_SCROLL_AREA_H_

#include "draw/controls/scroll/scroll_container.h"

#include <optional>

namespace NC::Winland::Draw::Controls {

// Holds controls at places of their own, e.g. windows inside a window, with
// scroll bars to reach those that stick out, on any side. They only appear
// when needed. The mouse wheel scrolls too.
//
//   ScrollArea workspace;
//   window.SetParent(&workspace);
//
// Scrolling moves the children: their positions are always relative to what
// shows. Nothing scrolls while a child fills the area (Control::FillsParent),
// e.g. a maximized window. Draws nothing but the bars.
class ScrollArea : public ScrollContainer {
protected:
  std::optional<Extent> Measure(Size viewport) const override;
  void OnLaidOut() override;
  void OnScrolled() override;
  void OnChildBoundsChanged(const Control & /*child*/) override { Layout(); }

private:
  // The bars' values that the children are placed for.
  int scrolled_x_ = 0, scrolled_y_ = 0;
};

} // namespace NC::Winland::Draw::Controls

#endif
