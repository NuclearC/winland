#ifndef WINLAND_APP_MAIN_VIEW_H_
#define WINLAND_APP_MAIN_VIEW_H_

#include "app/shortcut.h"
#include "app/window.h"
#include "draw/controls/control.h"
#include "draw/controls/menu.h"
#include "draw/controls/menu_bar.h"
#include "draw/controls/text/font_control.h"
#include "draw/text/font.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace NC::Winland::App {

// What most programs have in their main window: a menu bar, if any menus are
// added, and one control filling the rest. Give it to Application::Run.
//
// The menu items' shortcuts work wherever the focus is, unless the control
// there has a use for the key. Tab and the arrows move the focus.
//
// Programs that need to place more than one control derive from it and override
// LayoutContent, or put them in a control of their own.
class MainView : public Draw::Controls::FontControl {
public:
  // The window must outlive it.
  MainView(Window &window, std::shared_ptr<Draw::Text::Font> font);

  // Appends a menu to the bar, to add items to with AddItem below, or
  // Menu::AddItem for those without a shortcut. `&` marks the mnemonic.
  Draw::Controls::Menu &AddMenu(std::string title);
  // Adds an item that the shortcut chooses too, and shows that next to it.
  // Greyed out, neither works. Don't remove the item from the menu.
  Draw::Controls::MenuItem &AddItem(Draw::Controls::Menu &menu,
                                    std::string text, const Shortcut &shortcut,
                                    std::function<void()> on_click);

  // Fills the window below the menu bar with it.
  void SetContent(Draw::Controls::Control &content);

  // Below the menu bar.
  Draw::Rectangle GetContentArea() const override;

protected:
  // E.g. for an MdiArea.
  Draw::Controls::MenuBar &GetMenuBar() { return menu_bar_; }

  // Places what is in the view, inside `area`. Called whenever its size or the
  // font changed. Places the content from SetContent by default.
  virtual void LayoutContent(Draw::Rectangle const &area);

  void OnResized() override { Layout(); }
  void OnFontChanged() override;
  bool OnKey(const Draw::Controls::Input &input) override;

private:
  struct ItemShortcut {
    Shortcut shortcut;
    Draw::Controls::MenuItem *item;
  };

  void Layout();

  Window &window_;
  Draw::Controls::MenuBar menu_bar_; // in the view once it has a menu
  std::vector<ItemShortcut> shortcuts_;
  Draw::Controls::Control *content_ = nullptr;
};

} // namespace NC::Winland::App

#endif
