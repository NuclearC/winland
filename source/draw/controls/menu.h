#ifndef WINLAND_DRAW_CONTROLS_MENU_H_
#define WINLAND_DRAW_CONTROLS_MENU_H_

#include "draw/controls/menu/menu_item.h"
#include "draw/controls/menu/menu_pointer.h"
#include "draw/controls/text/font_control.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// A popup menu: a list of items in a box, shown above everything else until
// one is chosen or it is dismissed. The same class serves as a window's
// system menu, a context menu, or a drop-down from a menu bar.
//
//   Menu menu;
//   menu.SetFont(font);
//   menu.AddItem("Open", std::bind_front(&Editor::Open, &editor));
//   menu.AddSeparator();
//   menu.AddItem("Close", std::bind_front(&Editor::Close, &editor))
//       .SetShortcutText("Alt+F4");
//   ...
//   menu.Open(some_control, cursor); // e.g. on a right click
//
// While open, the menu holds the pointer capture:
//  - moving over items highlights them;
//  - releasing a button on an item chooses it, so press-drag-release works
//    as well as click-then-click;
//  - releasing the press that opened it, without moving away first, chooses
//    nothing, even if the menu opened right under the pointer;
//  - pressing outside the menu closes it, and the press goes no further;
//  - releasing outside closes it only if the pointer had been inside since
//    it opened (so releasing the press that opened it leaves it open).
// Keys: Up / Down move the highlight, Enter / Space choose, Escape or Alt
// closes. An item's mnemonic chooses it, or if several share it, highlights
// the next of them.
// The menu takes every key while open.
//
// The menu owns its items. Items take the menu's font.
class Menu : public FontControl {
public:
  Menu();
  ~Menu() override;

  // Appends an item and returns it, for further setup.
  MenuItem &AddItem(std::string text, std::function<void()> on_click = {});
  MenuItem &AddItem(std::unique_ptr<MenuItem> item);
  void AddSeparator();
  // Removes every item. Not while the menu is open.
  void Clear();
  // Removes the items after the first `count`. Closes the menu if it is open.
  void Truncate(size_t count);
  const std::vector<std::unique_ptr<MenuItem>> &GetItems() const {
    return items_;
  }

  // Shows the menu with its top-left corner at `position` (canvas
  // coordinates), moved as needed to fit inside the screen there
  // (Control::FindScreenAt), or else the root. It goes in the root of
  // `context`'s tree, above everything, with a surface from the root's
  // surface factory if there is one. Opening an open menu moves it.
  void Open(Control &context, Point position);
  // Hides the menu without choosing anything. Does nothing if closed.
  void Close();
  bool IsOpen() const { return open_; }
  // Highlights the first item, e.g. after opening the menu with a key.
  void HighlightFirst();

  // Called whenever the menu closes, chosen or not (before the chosen
  // item's callback).
  void SetOnClose(std::function<void()> on_close) {
    on_close_ = std::move(on_close);
  }

  // Sees every input that reaches the open menu before the menu handles it,
  // e.g. so a menu bar can switch menus as the pointer moves along it.
  // Return true to stop the menu from handling it. It may close this menu
  // or open another, but not destroy this one.
  void SetInputFilter(std::function<bool(const Input &)> filter) {
    input_filter_ = std::move(filter);
  }

  // Keys (keysyms) that close the menu and then go on to whoever would get them
  // without it, until the menu closes. Set them after opening it.
  void SetExitKeys(std::vector<std::uint32_t> keysyms) {
    exit_keys_ = std::move(keysyms);
  }

  // The pointer position the menu last saw (canvas coordinates): where it
  // was clicked, for items that start something at the pointer.
  Point GetLastCursor() const { return pointer_.GetLastPosition(); }

protected:
  void Draw(Canvas &cv) override;
  // Shows `input` to the filter first.
  bool OnInput(const Input &input) override;
  bool OnMotion(const Input &input) override;
  bool OnButton(const Input &input) override;
  // An open menu takes every key.
  bool OnKey(const Input &input) override;
  void OnFontChanged() override;
  void OnCaptureLost() override;
  // Closes it when the window becomes inactive.
  void OnWindowActiveChanged() override;
  // Not that of the window behind.
  std::optional<PointerShape> GetPointerShape(Point /*cursor*/) const override {
    return PointerShape::kArrow;
  }

private:
  // Sizes the menu and stacks the visible items in it.
  void Layout();
  // `position` (canvas coordinates) relative to `root`, moved so that the
  // menu fits inside the screen there.
  Point FitInArea(const Control &root, Point position) const;
  // The box the items are in: the control minus the drop shadow. Canvas
  // coordinates.
  Rectangle GetBox() const;
  // The selectable item under `p`, if any.
  MenuItem *SelectableItemAt(Point p) const;

  void SetHighlight(MenuItem *item);
  // Moves the highlight to the next selectable item in `direction` (+1
  // down, -1 up), wrapping around.
  void MoveHighlight(int direction);
  // A key that may be an item's mnemonic.
  void OnMnemonic(std::uint32_t keysym);
  // Closes the menu, then clicks the item.
  void Choose(MenuItem *item);

  std::vector<std::unique_ptr<MenuItem>> items_;
  MenuItem *highlighted_ = nullptr;
  bool open_ = false;
  MenuPointer pointer_;
  std::function<void()> on_close_;
  std::function<bool(const Input &)> input_filter_;
  std::vector<std::uint32_t> exit_keys_;
};

} // namespace NC::Winland::Draw::Controls

#endif
