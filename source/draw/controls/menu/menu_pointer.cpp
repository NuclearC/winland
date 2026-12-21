#include "menu_pointer.h"

namespace NC::Winland::Draw::Controls {
namespace {

// How far the pointer moves from where the menu opened before releasing the
// button chooses an item. Less is a click that shook a little.
constexpr int kArmDistance = 4;

} // namespace

void MenuPointer::Reset(Point position) {
  first_.reset();
  last_ = position;
  entered_ = false;
  armed_ = false;
}

void MenuPointer::Track(const Input &input, bool inside) {
  last_ = input.cursor;
  entered_ = entered_ || inside;
  if (!first_) {
    first_ = input.cursor;
  }
  if (input.IsPress() || GetDistance(last_, *first_) >= kArmDistance) {
    armed_ = true;
  }
}

} // namespace NC::Winland::Draw::Controls
