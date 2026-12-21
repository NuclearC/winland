#include "app/shortcut.h"

#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

#include <algorithm>

namespace NC::Winland::App {

namespace Controls = Draw::Controls;
namespace KeyModifier = Controls::KeyModifier;

namespace {

std::string GetKeyName(std::uint32_t keysym) {
  switch (keysym) {
  case XKB_KEY_Return:
    return "Enter";
  case XKB_KEY_Escape:
    return "Esc";
  case XKB_KEY_Delete:
    return "Del";
  default:
    break;
  }
  char name[64] = "";
  xkb_keysym_get_name(xkb_keysym_to_upper(keysym), name, sizeof(name));
  std::string text = name;
  std::ranges::replace(text, '_', ' '); // e.g. Page_Up
  return text;
}

} // namespace

bool Shortcut::Matches(const Controls::Input &input) const {
  constexpr std::uint32_t kAll = KeyModifier::kShift | KeyModifier::kShortcut;
  return input.IsKeyPress() && (input.args.key.modifiers & kAll) == modifiers &&
         Controls::FromKeypad(input.args.key.keysym) == keysym;
}

std::string Shortcut::GetText() const {
  std::string text;
  if (modifiers & KeyModifier::kLogo) {
    text += "Super+";
  }
  if (modifiers & KeyModifier::kCtrl) {
    text += "Ctrl+";
  }
  if (modifiers & KeyModifier::kAlt) {
    text += "Alt+";
  }
  if (modifiers & KeyModifier::kShift) {
    text += "Shift+";
  }
  return text + GetKeyName(keysym);
}

} // namespace NC::Winland::App
