#ifndef WINLAND_DRAW_CONTROLS_ICON_VIEW_H_
#define WINLAND_DRAW_CONTROLS_ICON_VIEW_H_

#include "draw/buffer.h"
#include "draw/controls/icon_view/icon_grid.h"
#include "draw/controls/icon_view/icon_item.h"
#include "draw/controls/icon_view/icon_metrics.h"
#include "draw/controls/icon_view/icon_order.h"
#include "draw/controls/items/item_view.h"
#include "draw/theme.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// A grid of items, each an icon with a label under it: the desktop's icons,
// or the files in a folder.
//
//   IconView view;
//   view.SetFont(font);
//   view.AddItem("Terminal", LoadPng("./terminal.png"),
//                std::bind_front(StartTerminal));
//
// Pressing an item selects it, a double click opens it, and a left press
// beside the items deselects. The right button selects too, and opens the
// item's menu (SetOnMenu). Without one it isn't handled, so whoever is behind
// can open a menu.
//
// Items are known by their index. Where they go is up to the layout: in order
// on a grid, or (kFree) anywhere. The user can drag them around with the left
// button, except for items made not movable. On a grid, an item dropped
// somewhere takes that place in the order, and the others make room; their
// indices stay the same. Labels wrap, and are
// cut short with "..." if they are still too long, except that of an item
// the user selected: it shows in full, over the items below. Nothing is
// drawn behind the items.
//
// Items that don't fit are cut off; put the view in a ScrollView to scroll to
// them.
//
// Pressing an item gives the view the keyboard focus. The arrow keys then
// select the next item that way, Home and End the first and last, and Enter
// opens the selected one.
class IconView : public ItemView {
public:
  enum class Layout {
    kRows,    // left to right, then the next row
    kRowsUp,  // left to right along the bottom, then the row above
    kColumns, // top to bottom, then the next column
    // Each item has a position of its own. Until it is given one
    // (SetItemPosition, or dragging) it takes a free place, found as in
    // kColumns.
    kFree,
  };

  explicit IconView(Layout layout = Layout::kRows) : layout_(layout) {}

  Layout GetLayout() const { return layout_; }
  // Positions in kFree are remembered while another layout is used.
  void SetLayout(Layout layout);

  // ---- Items ---------------------------------------------------------------

  // Appends an item and returns its index. The icon (see LoadPng) is shown
  // centred in kIconSize x kIconSize; it may be null. `on_open` runs on a
  // double click, and may change the view's items.
  std::size_t AddItem(std::string label, std::shared_ptr<const Buffer> icon,
                      std::function<void()> on_open = {});
  // The items after it move down by one index. The selection stays on the
  // item it was on.
  void RemoveItem(std::size_t index);
  void Clear();
  std::size_t GetItemCount() const override { return items_.size(); }

  const std::string &GetLabel(std::size_t index) const;
  void SetLabel(std::size_t index, std::string label);
  void SetIcon(std::size_t index, std::shared_ptr<const Buffer> icon);

  // Called on a right press on the item, with the cursor (canvas
  // coordinates), e.g. to open a menu there. May change the view's items.
  void SetOnMenu(std::size_t index, std::function<void(Point cursor)> on_menu);

  // Ties an item to whatever it stands for, to find it again: indices change
  // as items are removed. Only compared, never followed.
  void SetKey(std::size_t index, const void *key);
  // The item with this (non-null) key, if any.
  std::optional<std::size_t> FindKey(const void *key) const;

  // ---- Positions (kFree) ---------------------------------------------------

  // Top-left corner of the item's cell (GetCellSize), relative to the view.
  // The position only counts in kFree. An item that would stick out of the
  // view is shown moved inside, but goes back if the view grows again.
  Point GetItemPosition(std::size_t index) const;
  void SetItemPosition(std::size_t index, Point position);
  // Whether the user can drag the item, in any layout. On by default. An
  // item that isn't movable can still be moved with SetItemPosition, or to
  // make room for another.
  bool IsMovable(std::size_t index) const {
    return items_.at(index).IsMovable();
  }
  void SetMovable(std::size_t index, bool movable);
  // Called when the user starts dragging an item: once it moves, not on the
  // press. Must not change the view's items.
  void SetOnDragStart(std::function<void()> on_drag_start) {
    on_drag_start_ = std::move(on_drag_start);
  }

  // The space an item takes, whatever its label. Depends on the font.
  Size GetCellSize() const;
  // The space all items take together on the grid, with the view's size.
  Size GetUsedSize() const { return GetGrid().GetUsedSize(items_.size()); }

  // All the room there is, or more if the items don't fit in that. In kFree
  // they always do.
  Size GetPreferredSize(Size available) const override;

  // ---- Selection -----------------------------------------------------------

  // Doesn't make the label show in full, as the user selecting it does.
  void SetSelected(std::optional<std::size_t> index) override;
  // Opens the selected item, as a double click on it does. False if none is
  // selected.
  bool OpenSelected();

  // Called when the user selects an item, also if it was selected already.
  // Must not change the view's items.
  void SetOnSelect(std::function<void()> on_select) {
    on_select_ = std::move(on_select);
  }

  // Scrolls whatever the view is in to show the item. Not for kFree views that
  // have no size yet.
  void ScrollToItem(std::size_t index);

  // Counts only the icon and the label, not the rest of the cell.
  std::optional<std::size_t> ItemAt(Point p) const override;

  // ---- Looks ---------------------------------------------------------------

  // Of the labels of unselected items. &Theme::text by default.
  void SetTextColor(ThemeColor color);

  static constexpr int kIconSize = IconMetrics::kIconSize;

protected:
  void Draw(Canvas &cv) override;
  bool OnMotion(const Input &input) override;
  bool OnButton(const Input &input) override;
  bool OnKey(const Input &input) override;
  void OnCaptureLost() override;
  void OnFontChanged() override;
  void OnWindowActiveChanged() override;

private:
  int GetCellHeight() const;
  IconGrid GetGrid() const { return GetGridFor(GetSize()); }
  // If the view had that size.
  IconGrid GetGridFor(Size size) const;
  // Top-left corner of an item's cell, in canvas coordinates.
  CellPosition GetCellPosition(std::size_t index) const;

  // ---- Positions (kFree) ---------------------------------------------------

  // Gives every item without a position a free place. Waits until the view
  // has a size.
  void PlaceItems() const;
  // The first free place from `slot` on, which is moved past it.
  Point FindFreePlace(const IconGrid &grid, std::size_t &slot) const;
  // True if a cell at `p` wouldn't cover an item that has a position.
  bool IsFree(const IconGrid &grid, Point p) const;

  // Whether the item's label shows in full.
  bool ShowsFullLabel(std::size_t index) const;

  // ---- Input ---------------------------------------------------------------

  void SelectByUser(std::optional<std::size_t> index);

  // Selects the item a key leads to from the selected one, if there is one.
  void SelectWithKey(std::uint32_t keysym);
  // The nearest item from `from` in a direction: one of dx and dy is 1 or -1,
  // the other 0.
  std::optional<std::size_t> FindNeighbour(std::size_t from, int dx,
                                           int dy) const;
  // The item at that place in the order.
  std::optional<std::size_t> FindSlot(std::size_t slot) const;

  // True if `p` (canvas coordinates) is on the icon or label of the item.
  bool IsOnItem(std::size_t index, Point p) const;

  // A press on the item, or beside all of them.
  bool OnLeftPress(std::optional<std::size_t> index, const Input &input);
  bool OnRightPress(std::optional<std::size_t> index, const Input &input);

  // Starts following the pointer with the item.
  void StartDrag(std::size_t index, Point cursor);
  // Moves the dragged item along with the pointer.
  void UpdateDrag(Point cursor);
  // The button was released: leaves the item where it is, or on a grid, in
  // the place nearest to that.
  void Drop();
  // Stops following the pointer. On a grid, the item goes back to its place.
  void EndDrag();
  // True if the item is being dragged over the grid, off its own place.
  bool IsDraggedOffGrid(std::size_t index) const;

  // Draws the item, if it is inside `clip`.
  void DrawItem(Canvas &cv, Rectangle const &clip, std::size_t index) const;

  Layout layout_;
  ThemeColor text_color_ = &Theme::text;
  // Mutable for their positions, which are found when first needed: the view
  // may have no size yet when items are added.
  mutable std::vector<IconItem> items_;
  IconOrder order_; // on a grid
  // The selected item was selected with the mouse or the keyboard.
  bool selected_by_user_ = false;
  std::function<void()> on_select_;

  // The left button is held on a movable item.
  struct Drag {
    std::size_t index;
    Point start_cursor;   // canvas coordinates
    Point start_position; // relative to the view, as is the next
    Point position;       // where it is now
    bool moving;          // went far enough to be a drag and not a click
  };
  std::optional<Drag> drag_;
  std::function<void()> on_drag_start_;
};

} // namespace NC::Winland::Draw::Controls

#endif
