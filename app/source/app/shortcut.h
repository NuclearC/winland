#ifndef WINLAND_APP_SHORTCUT_H_
#define WINLAND_APP_SHORTCUT_H_

#include "draw/controls/input.h"

#include <cstdint>
#include <string>

namespace NC::Winland::App {

// A key that does something wherever the focus is, e.g.
//
//   {Controls::KeyModifier::kCtrl, XKB_KEY_s}
//   {0, XKB_KEY_F5}
//
// Letters work with Ctrl or Alt; on their own they are for typing.
struct Shortcut {
  std::uint32_t modifiers = 0; // KeyModifier bits: exactly these
  std::uint32_t keysym = 0;    // XKB_KEY_*; letters in lower case

  // Whether the input is this key going down.
  bool Matches(const Draw::Controls::Input &input) const;
  // For a menu item, e.g. "Ctrl+S".
  std::string GetText() const;
};

} // namespace NC::Winland::App

#endif
