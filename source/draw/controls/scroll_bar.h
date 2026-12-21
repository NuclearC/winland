#ifndef WINLAND_DRAW_CONTROLS_SCROLL_BAR_H_
#define WINLAND_DRAW_CONTROLS_SCROLL_BAR_H_

#include "draw/controls/control.h"
#include "draw/controls/scroll/arrow_button.h"
#include "draw/controls/scroll/scroll_range.h"

#include <functional>
#include <optional>
#include <utility>

namespace NC::Winland::Draw::Controls {

// A scroll bar: an arrow button at each end, and between them a track with a
// thumb that shows the position. Clicking an arrow scrolls a line, pressing
// the track a page towards the pointer, and the thumb can be dragged.
// The mouse wheel scrolls it too, while the pointer is over it: a horizontal
// bar also with a wheel that only goes up and down.
//
//   ScrollBar bar(ScrollBar::Orientation::kVertical);
//   bar.SetRange(text_height, view_height);
//   bar.SetOnScroll(std::bind_front(&Viewer::ScrollTo, this));
//
// Only keeps a number: what it scrolls is up to the owner. To scroll a whole
// control, put it in a ScrollView.
class ScrollBar : public Control {
public:
  enum class Orientation { kHorizontal, kVertical };

  explicit ScrollBar(Orientation orientation);

  // How thick a bar should be. Its length is up to the owner.
  static constexpr int kThickness = 17;

  // ---- Range ---------------------------------------------------------------

  // The length of what is scrolled, and how much of that shows at once, in
  // the same unit (e.g. pixels). If all of it shows, the bar is greyed out.
  void SetRange(int total, int page);
  // How much one click on an arrow scrolls.
  int GetLineStep() const { return line_step_; }
  void SetLineStep(int step) { line_step_ = step; }

  // From 0 up to total - page. Setting it doesn't call the callback.
  int GetValue() const { return range_.GetValue(); }
  void SetValue(int value);
  bool CanScroll() const { return range_.CanScroll(); }

  // ---- Scrolling -----------------------------------------------------------

  // Scrolls as if the user did: calls the callback if the value changed.
  void ScrollTo(int value);
  void ScrollBy(int distance) { ScrollTo(GetValue() + distance); }

  // Scrolls by steps of the mouse wheel, a few lines each. Parts of one add up.
  // False if there is nothing to scroll.
  bool ScrollBySteps(double steps);

  // Called with the new value whenever the user scrolls.
  void SetOnScroll(std::function<void(int value)> on_scroll) {
    on_scroll_ = std::move(on_scroll);
  }
  // True while the user drags the thumb.
  bool IsDragging() const { return thumb_grab_.has_value(); }
  // Called when the user lets go of the thumb.
  void SetOnDragEnd(std::function<void()> on_drag_end) {
    on_drag_end_ = std::move(on_drag_end);
  }

protected:
  void Draw(Canvas &cv) override;
  // Opaque: no pointer input goes to what is behind.
  bool OnMotion(const Input &input) override;
  bool OnButton(const Input &input) override;
  bool OnScroll(const Input &input) override;
  void OnCaptureLost() override { EndDrag(); }
  void OnResized() override;

private:
  // A part of the bar, along it, from its top or left end.
  struct Span {
    int start, length;
  };

  bool IsVertical() const { return orientation_ == Orientation::kVertical; }
  int GetLength() const;
  // Where `cursor` (canvas coordinates) is along the bar.
  int GetPositionAlong(Point cursor) const;
  // What is at `span` along the bar, as thick as the bar.
  Rectangle GetPart(Span span) const;

  int GetArrowLength() const;
  // Where the thumb can be. Shares a line with the arrow buttons.
  Span GetTrack() const;
  // None if there is nothing to scroll, or no room.
  std::optional<Span> GetThumb() const;

  void ScrollLineBack() { ScrollBy(-line_step_); }
  void ScrollLineForward() { ScrollBy(line_step_); }
  void ScrollPage(int direction);
  // Scrolls to where the thumb, started at `start`, would be.
  void DragThumbTo(int start);
  // Lets go of the thumb, if it is held.
  void EndDrag();

  Orientation orientation_;
  ScrollRange range_;
  int line_step_ = 20;
  double wheel_rest_ = 0; // what was too little to scroll by one
  std::function<void(int)> on_scroll_;
  std::function<void()> on_drag_end_;

  // Children of the bar.
  ArrowButton back_button_, forward_button_;

  // While the thumb is dragged: how far from its start it was grabbed.
  std::optional<int> thumb_grab_;
};

} // namespace NC::Winland::Draw::Controls

#endif
