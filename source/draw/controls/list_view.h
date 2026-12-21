#ifndef WINLAND_DRAW_CONTROLS_LIST_VIEW_H_
#define WINLAND_DRAW_CONTROLS_LIST_VIEW_H_

#include "draw/controls/items/item_view.h"
#include "draw/controls/list_view/list_scroller.h"
#include "draw/controls/list_view/type_ahead.h"
#include "draw/controls/text/text_cache.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// A list of texts, one per row, of which one can be selected. Has scroll bars
// of its own, which appear when needed.
//
//   ListView list;
//   list.SetFont(font);
//   list.AddItem("First");
//   list.AddItem("Second");
//   list.SetOnOpen([&](std::size_t index) { Open(list.GetText(index)); });
//
// Pressing a row selects it, and so does moving over others with the left
// button held. A double click opens it. The right button selects too, and opens
// a menu (SetOnMenu).
//
// Any press gives the list the keyboard focus, as does Tab. A dotted line marks
// the current row while it has it. Then
//  - Up, Down, Page Up, Page Down, Home and End select another row;
//  - Left and Right scroll sideways, if there is more there;
//  - Enter opens the selected row;
//  - typing selects the next row that starts with what is typed. The same
//    letter over and over goes through all the rows starting with it.
//
// Items are known by their index, from the top.
class ListView : public ItemView {
public:
  ListView();

  // ---- Items ---------------------------------------------------------------

  // Appends an item and returns its index.
  std::size_t AddItem(std::string text);
  // Puts it before the item at `index`, or at the end for GetItemCount(). The
  // selection stays on the item it was on, as it does in RemoveItem.
  void InsertItem(std::size_t index, std::string text);
  void RemoveItem(std::size_t index);
  // Replaces all items. Quicker than adding many one by one. Selects none.
  void SetItems(std::vector<std::string> texts);
  void Clear() { SetItems({}); }
  std::size_t GetItemCount() const override { return items_.size(); }

  const std::string &GetText(std::size_t index) const {
    return items_.at(index).text;
  }
  void SetText(std::size_t index, std::string text);

  std::optional<std::size_t> ItemAt(Point p) const override;

  // ---- Selection -----------------------------------------------------------

  // Scrolls to the item. Doesn't call the callback.
  void SetSelected(std::optional<std::size_t> index) override;

  // ---- Callbacks -----------------------------------------------------------
  //
  // All may change the items.

  // The user selected another item.
  void SetOnSelect(std::function<void(std::size_t index)> on_select) {
    on_select_ = std::move(on_select);
  }
  // A double click on an item, or Enter. Without it, the list leaves Enter to
  // others.
  void SetOnOpen(std::function<void(std::size_t index)> on_open) {
    on_open_ = std::move(on_open);
  }
  // A right press on an item, which is selected by then, with the cursor
  // (canvas coordinates), e.g. to open a menu there.
  void SetOnMenu(std::function<void(Point cursor)> on_menu) {
    on_menu_ = std::move(on_menu);
  }

  // ---- Looks ---------------------------------------------------------------

  // Whether there is a line around the list. There is by default; turn it off
  // where there is one already, e.g. when filling a frame's client area.
  void SetOutlined(bool outlined);

protected:
  void Draw(Canvas &cv) override;
  // Takes the focus on a press, also one on the scroll bars.
  bool OnPreviewInput(const Input &input) override;
  bool OnMotion(const Input &input) override;
  bool OnButton(const Input &input) override;
  bool OnKey(const Input &input) override;
  void OnFocusChanged(bool has_focus) override;
  void OnWindowActiveChanged() override { RequestRedraw(); }
  void OnFontChanged() override;
  void OnResized() override { PlaceScroller(); }
  // Opaque, so not that of what is behind.
  std::optional<PointerShape> GetPointerShape(Point /*cursor*/) const override {
    return PointerShape::kArrow;
  }

private:
  struct Item {
    std::string text;
    int width = 0; // of the text
    mutable TextCache rendered;
  };

  Item MakeItem(std::string text) const;
  int GetRowHeight() const;
  // Where the rows show: inside the outline and the bars. Canvas coordinates.
  Rectangle GetRowArea() const;
  // The row at that height, which may be above the first (negative) or below
  // the last one. There has to be a font.
  int RowAt(int y) const;

  void PlaceScroller();
  // Call when the items changed: adapts the scroll bars.
  void UpdateContentSize();
  // Scrolls as little as needed for the row to show.
  void ScrollToRow(std::size_t index);

  // Selects an item and scrolls to it. Calls the callback, last, if it wasn't
  // selected.
  void SelectByUser(std::size_t index);
  void Open(std::size_t index);

  // Where a key that moves the selection leads. None for other keys.
  std::optional<std::size_t> FindKeyTarget(std::uint32_t keysym) const;
  // Sideways. False if there is nothing to scroll.
  bool ScrollWithKey(std::uint32_t keysym, bool pressed);
  // Selects the item that what was typed so far, with this character, leads to.
  void OnTyped(char32_t c, std::uint32_t time_msec);
  // The next item starting with `prefix`, from `from` on and around.
  std::optional<std::size_t> FindPrefix(const std::string &prefix,
                                        std::size_t from) const;

  void DrawRow(Canvas &cv, Rectangle const &area, std::size_t index) const;

  std::vector<Item> items_;
  // The row the keyboard is on: the selected one, or where that was. 0 if
  // there are no items.
  std::size_t current_ = 0;

  ListScroller scroller_; // a child; input it doesn't use comes to us
  bool outlined_ = true;
  TypeAhead type_ahead_;

  std::function<void(std::size_t)> on_select_, on_open_;
  std::function<void(Point)> on_menu_;
};

} // namespace NC::Winland::Draw::Controls

#endif
