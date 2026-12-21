#ifndef WINLAND_DRAW_CONTROLS_MENU_MENU_ITEM_H_
#define WINLAND_DRAW_CONTROLS_MENU_MENU_ITEM_H_

#include "draw/controls/menu/menu_entry.h"
#include "draw/controls/text/text_cache.h"

#include <functional>
#include <string>
#include <utility>

namespace NC::Winland::Draw::Controls {

// One line of a Menu: a command. The menu it is in tracks the pointer and
// keys, highlights it, and clicks it.
//
// Derive from it for other kinds of lines (see MenuSeparator), and add them
// with Menu::AddItem.
class MenuItem : public MenuEntry {
public:
  explicit MenuItem(std::string text = {}, std::function<void()> on_click = {});

  // Called when the item is chosen, after the menu has closed. It may open
  // another menu or change this one, but not destroy it.
  void SetOnClick(std::function<void()> on_click) {
    on_click_ = std::move(on_click);
  }
  // Does nothing if the item isn't selectable.
  void Click();

  // Shown right-aligned after the text, e.g. "Alt+F4". Only a label: the
  // shortcut itself is up to the owner.
  const std::string &GetShortcutText() const { return shortcut_; }
  void SetShortcutText(std::string shortcut);

  // Shows a check mark left of the text, e.g. for an option that is on. Only
  // a mark: choosing the item doesn't change it, its callback may.
  bool IsChecked() const { return checked_; }
  void SetChecked(bool checked);

  // The space the item needs with its font: the text, and the shortcut
  // text if any.
  virtual int GetTextWidth() const { return MeasureText(); }
  virtual int GetShortcutWidth() const;
  virtual int GetPreferredHeight() const;

protected:
  void Draw(Canvas &cv) override;

private:
  // Draws the check mark, in the space left of the text.
  void DrawCheck(Canvas &cv, Color const &color) const;

  bool checked_ = false;
  std::string shortcut_;
  mutable TextCache rendered_shortcut_;
  std::function<void()> on_click_;
};

} // namespace NC::Winland::Draw::Controls

#endif
