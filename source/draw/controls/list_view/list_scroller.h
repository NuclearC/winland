#ifndef WINLAND_DRAW_CONTROLS_LIST_VIEW_LIST_SCROLLER_H_
#define WINLAND_DRAW_CONTROLS_LIST_VIEW_LIST_SCROLLER_H_

#include "draw/controls/scroll/scroll_container.h"

#include <optional>

namespace NC::Winland::Draw::Controls {

// The scroll bars of a ListView. Only knows how big the rows are together, and
// how far they are scrolled: the list draws them. Plain ints, as a long list is
// higher than a control can be.
class ListScroller : public ScrollContainer {
public:
  void SetContentSize(int width, int height) {
    width_ = width;
    height_ = height;
    Layout();
  }

  int GetScrollX() const { return x_; }
  int GetScrollY() const { return y_; }

protected:
  std::optional<Extent> Measure(Size /*viewport*/) const override {
    return Extent{.x = {width_, x_}, .y = {height_, y_}};
  }
  void OnLaidOut() override { OnScrolled(); }
  void OnScrolled() override {
    x_ = GetHorizontalBar().GetValue();
    y_ = GetVerticalBar().GetValue();
    RequestRedraw(); // the list too, as it is our parent
  }

private:
  int width_ = 0, height_ = 0;
  int x_ = 0, y_ = 0;
};

} // namespace NC::Winland::Draw::Controls

#endif
