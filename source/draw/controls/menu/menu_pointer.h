#ifndef WINLAND_DRAW_CONTROLS_MENU_MENU_POINTER_H_
#define WINLAND_DRAW_CONTROLS_MENU_MENU_POINTER_H_

#include "draw/controls/geometry.h"
#include "draw/controls/input.h"

#include <optional>

namespace NC::Winland::Draw::Controls {

// Follows the pointer while a menu is open, to tell what releasing a button
// means: choosing or dismissing, or just the end of the press that opened
// the menu.
class MenuPointer {
public:
  // The menu opened at `position` (canvas coordinates).
  void Reset(Point position);
  // Call with every pointer input. `inside` is whether it is over the menu.
  void Track(const Input &input, bool inside);

  // The pointer has been over the menu since it opened.
  bool HasEntered() const { return entered_; }
  // The pointer went away from where it was first seen, or pressed a button:
  // only then a release counts.
  bool IsArmed() const { return armed_; }
  // The position last seen; where the menu opened, before any input.
  Point GetLastPosition() const { return last_; }

private:
  std::optional<Point> first_;
  Point last_{0, 0};
  bool entered_ = false;
  bool armed_ = false;
};

} // namespace NC::Winland::Draw::Controls

#endif
