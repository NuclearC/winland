#ifndef WINLAND_DRAW_CONTROLS_SCROLL_SCROLL_RANGE_H_
#define WINLAND_DRAW_CONTROLS_SCROLL_SCROLL_RANGE_H_

#include <algorithm>

namespace NC::Winland::Draw::Controls {

// Which part of something long shows through something short, along one axis.
// In any unit, e.g. pixels.
class ScrollRange {
public:
  // `total` is the length of the whole, `page` how much of it shows at once.
  // The value stays, as far as it still can.
  void SetLengths(int total, int page) {
    page_ = std::max(0, page);
    max_ = std::max(0, total - page_);
    SetValue(value_);
  }

  // How far it is scrolled: 0 shows the start, GetMax() the end. Values
  // outside of that are moved inside.
  int GetValue() const { return value_; }
  void SetValue(int value) { value_ = std::clamp(value, 0, max_); }

  int GetMax() const { return max_; }
  int GetPage() const { return page_; }
  // False if all of it shows.
  bool CanScroll() const { return max_ > 0; }

  bool operator==(const ScrollRange &) const = default;

private:
  int page_ = 0;
  int max_ = 0;
  int value_ = 0;
};

} // namespace NC::Winland::Draw::Controls

#endif
