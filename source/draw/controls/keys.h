#ifndef WINLAND_DRAW_CONTROLS_KEYS_H_
#define WINLAND_DRAW_CONTROLS_KEYS_H_

#include <cstdint>

// What controls need to know about keys: keysyms and modifiers, as in Input's
// args.key. Only keys.cpp looks at xkbcommon's keysyms; controls go by Key and
// the typed character.
namespace NC::Winland::Draw::Controls {

// Bits of args.key.modifiers. The same as WLR_MODIFIER_*, without needing
// wlroots' headers.
namespace KeyModifier {

inline constexpr std::uint32_t kShift = 1 << 0;
inline constexpr std::uint32_t kCtrl = 1 << 2;
inline constexpr std::uint32_t kAlt = 1 << 3;
inline constexpr std::uint32_t kLogo = 1 << 6;

// With any of these, a key is a shortcut rather than typing or moving.
inline constexpr std::uint32_t kShortcut = kCtrl | kAlt | kLogo;

} // namespace KeyModifier

// The keys controls act on. The keypad's arrows, Home, End, Page Up, Page
// Down, Delete and Enter are the same as the main keyboard's.
enum class Key : std::uint8_t {
  kOther, // any other key, e.g. one that types a character
  kEnter,
  kEscape,
  kSpace,
  kTab, // also Shift+Tab, whatever keysym it gives
  kBackSpace,
  kDelete,
  kLeft,
  kRight,
  kUp,
  kDown,
  kHome,
  kEnd,
  kPageUp,
  kPageDown,
  kAlt, // left or right
};

// Which Key a keysym is.
Key ToKey(std::uint32_t keysym);

// The main keyboard's keysym for one of the keypad's that does the same (see
// Key). Others stay as they are. For matching keysyms, e.g. of shortcuts.
std::uint32_t FromKeypad(std::uint32_t keysym);

// The character the key types; 0 if none. Doesn't look at modifiers: with
// KeyModifier::kShortcut, a key types nothing.
char32_t GetTypedChar(std::uint32_t keysym);

} // namespace NC::Winland::Draw::Controls

#endif
