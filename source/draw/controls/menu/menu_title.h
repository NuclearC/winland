#ifndef WINLAND_DRAW_CONTROLS_MENU_MENU_TITLE_H_
#define WINLAND_DRAW_CONTROLS_MENU_MENU_TITLE_H_

#include "draw/controls/menu.h"
#include "draw/controls/menu/menu_entry.h"

#include <string>

namespace NC::Winland::Draw::Controls {

// One title on a MenuBar, and the menu it opens. The bar handles its input.
// The menu takes the title's font.
class MenuTitle : public MenuEntry {
public:
  explicit MenuTitle(std::string text);

  Menu &GetMenu() { return menu_; }

  // The width that fits the text with the current font.
  int GetPreferredWidth() const;

protected:
  void Draw(Canvas &cv) override;
  void OnFontChanged() override { menu_.SetFont(GetFont()); }

private:
  Menu menu_;
};

} // namespace NC::Winland::Draw::Controls

#endif
