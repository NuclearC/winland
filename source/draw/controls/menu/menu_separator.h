#ifndef WINLAND_DRAW_CONTROLS_MENU_MENU_SEPARATOR_H_
#define WINLAND_DRAW_CONTROLS_MENU_MENU_SEPARATOR_H_

#include "draw/controls/menu/menu_item.h"

namespace NC::Winland::Draw::Controls {

// A horizontal line between groups of menu items. Never highlighted or
// chosen.
class MenuSeparator : public MenuItem {
public:
  bool IsSelectable() const override { return false; }
  int GetTextWidth() const override { return 0; }
  int GetShortcutWidth() const override { return 0; }
  int GetPreferredHeight() const override { return kHeight; }

protected:
  void Draw(Canvas &cv) override;

private:
  static constexpr int kHeight = 7;
};

} // namespace NC::Winland::Draw::Controls

#endif
