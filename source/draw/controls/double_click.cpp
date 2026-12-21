#include "double_click.h"

namespace NC::Winland::Draw::Controls {
namespace {

constexpr std::uint32_t kDoubleClickMsec = 400;

} // namespace

bool DoubleClick::Press(std::size_t index, std::uint32_t time_msec) {
  // Unsigned, so it also works when the time wraps around.
  if (last_ && last_->index == index &&
      time_msec - last_->time_msec <= kDoubleClickMsec) {
    last_.reset();
    return true;
  }
  last_ = LastPress{index, time_msec};
  return false;
}

} // namespace NC::Winland::Draw::Controls
