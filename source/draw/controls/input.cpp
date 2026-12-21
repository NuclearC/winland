#include "input.h"

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace NC::Winland::Draw::Controls {

bool Input::IsPress() const {
  return type == InputType::kButton && args.button.pressed;
}

bool Input::IsRelease() const {
  return type == InputType::kButton && !args.button.pressed;
}

bool Input::IsLeftButton() const {
  return type == InputType::kButton && args.button.button == BTN_LEFT;
}

bool Input::IsRightButton() const {
  return type == InputType::kButton && args.button.button == BTN_RIGHT;
}

bool Input::IsKeyPress() const {
  return type == InputType::kKey && args.key.pressed;
}

bool Input::IsAltKey() const {
  return type == InputType::kKey && (args.key.keysym == XKB_KEY_Alt_L ||
                                     args.key.keysym == XKB_KEY_Alt_R);
}

} // namespace NC::Winland::Draw::Controls
