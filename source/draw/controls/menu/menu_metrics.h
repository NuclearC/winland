#ifndef WINLAND_DRAW_CONTROLS_MENU_MENU_METRICS_H_
#define WINLAND_DRAW_CONTROLS_MENU_MENU_METRICS_H_

// Sizes (pixels) the menu and its items have to agree on.
namespace NC::Winland::Draw::Controls::MenuMetrics {

inline constexpr int kTextLeft = 14;    // the check mark goes there
inline constexpr int kTextRight = 12;   // after the text or shortcut
inline constexpr int kShortcutGap = 20; // between text and shortcut column

// What the shortcut column takes from the text, for shortcuts this wide.
constexpr int GetShortcutColumnWidth(int shortcut_width) {
  return shortcut_width > 0 ? kShortcutGap + shortcut_width : 0;
}

} // namespace NC::Winland::Draw::Controls::MenuMetrics

#endif
