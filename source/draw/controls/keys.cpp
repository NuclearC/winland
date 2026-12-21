#include "keys.h"

#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

namespace NC::Winland::Draw::Controls {

bool IsEnterKey(std::uint32_t keysym) {
  return FromKeypad(keysym) == XKB_KEY_Return;
}

std::uint32_t FromKeypad(std::uint32_t keysym) {
  switch (keysym) {
  case XKB_KEY_KP_Left:
    return XKB_KEY_Left;
  case XKB_KEY_KP_Right:
    return XKB_KEY_Right;
  case XKB_KEY_KP_Up:
    return XKB_KEY_Up;
  case XKB_KEY_KP_Down:
    return XKB_KEY_Down;
  case XKB_KEY_KP_Home:
    return XKB_KEY_Home;
  case XKB_KEY_KP_End:
    return XKB_KEY_End;
  case XKB_KEY_KP_Page_Up:
    return XKB_KEY_Page_Up;
  case XKB_KEY_KP_Page_Down:
    return XKB_KEY_Page_Down;
  case XKB_KEY_KP_Delete:
    return XKB_KEY_Delete;
  case XKB_KEY_KP_Enter:
    return XKB_KEY_Return;
  default:
    return keysym;
  }
}

char32_t GetTypedChar(std::uint32_t keysym) {
  const char32_t c = xkb_keysym_to_utf32(keysym);
  return c >= 0x20 && c != 0x7f ? c : 0;
}

} // namespace NC::Winland::Draw::Controls
