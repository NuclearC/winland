#ifndef WINLAND_DRAW_CONTROLS_LIST_VIEW_H_
#define WINLAND_DRAW_CONTROLS_LIST_VIEW_H_

#include "draw/controls/items/item_view.h"
#include "draw/controls/list_view/list_cell.h"
#include "draw/controls/list_view/list_scroller.h"
#include "draw/controls/list_view/type_ahead.h"
#include "draw/controls/text/text_cache.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// A list of rows, of which one can be selected. Has scroll bars of its own,
// which appear when needed.
//
//   ListView list;
//   list.SetFont(font);
//   list.AddItem("First");
//   list.AddItem("Second");
//   list.SetOnOpen([&](std::size_t index) { Open(list.GetText(index)); });
//
// A row is a ListRow: a cell per column. Cells draw themselves, so a row can
// show more than text, e.g. an IconTextCell, or a ListCell of your own:
//
//   list.SetColumns({{.title = "Name"},
//                    {.title = "Size", .width = 60, .align = CellAlign::kRight}});
//   list.AddRow({std::make_shared<IconTextCell>(icon, "readme.md"),
//                MakeTextCell("2 KB")});
//
// Without columns the list has one, as wide as its widest cell, and no header.
// With them there is a header with their titles (SetHeaderVisible). Dragging
// the line between two titles makes the column on its left wider or narrower;
// pressing a title calls SetOnColumnClick's callback, e.g. to sort.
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
  std::size_t AddRow(ListRow row);
  // Puts it before the item at `index`, or at the end for GetItemCount(). The
  // selection stays on the item it was on, as it does in RemoveItem.
  void InsertRow(std::size_t index, ListRow row);
  void RemoveItem(std::size_t index);
  // Replaces all items. Quicker than adding many one by one. Selects none.
  void SetRows(std::vector<ListRow> rows);
  void Clear() { SetRows({}); }
  std::size_t GetItemCount() const override { return items_.size(); }

  const ListRow &GetRow(std::size_t index) const {
    return items_.at(index).cells;
  }
  // Null if the row has no cell there.
  ListCell *GetCell(std::size_t index, std::size_t column) const;
  // Grows the row if it has fewer cells.
  void SetCell(std::size_t index, std::size_t column, ListCellPtr cell);
  // Call after changing a row's cells yourself, so they are measured again.
  void NoteRowChanged(std::size_t index);

  // The same for rows of one text.
  std::size_t AddItem(std::string text) {
    return AddRow(MakeTextRow({std::move(text)}));
  }
  void InsertItem(std::size_t index, std::string text) {
    InsertRow(index, MakeTextRow({std::move(text)}));
  }
  void SetItems(std::vector<std::string> texts);

  // The first cell's text (ListCell::GetText).
  const std::string &GetText(std::size_t index) const;
  // Replaces the first cell with a TextCell.
  void SetText(std::size_t index, std::string text) {
    SetCell(index, 0, MakeTextCell(std::move(text)));
  }

  // ---- Columns -------------------------------------------------------------

  struct Column {
    std::string title;
    // In pixels, with the padding. 0 fits the widest cell and the title.
    int width = 0;
    CellAlign align = CellAlign::kLeft;
  };

  // None for the one column without a header.
  void SetColumns(std::vector<Column> columns);
  const std::vector<Column> &GetColumns() const { return columns_; }
  // As Column::width.
  void SetColumnWidth(std::size_t column, int width);
  // How wide it is now, whether set or fitted.
  int GetColumnWidth(std::size_t column) const;

  // Whether the titles show, while there are columns. They do by default.
  void SetHeaderVisible(bool visible);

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
  // A click on a column's title.
  void SetOnColumnClick(std::function<void(std::size_t column)> on_click) {
    on_column_click_ = std::move(on_click);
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
  void OnCaptureLost() override;
  bool OnKey(const Input &input) override;
  void OnFocusChanged(bool has_focus) override;
  void OnWindowActiveChanged() override { RequestRedraw(); }
  void OnFontChanged() override;
  void OnResized() override { PlaceScroller(); }
  // Opaque, so not that of what is behind.
  std::optional<PointerShape> GetPointerShape(Point cursor) const override;

private:
  struct Item {
    ListRow cells;
    std::vector<int> widths; // of the cells, without padding
    int height = 0;          // of the tallest cell
  };
  // What the pointer is held for.
  enum class Drag { kNone, kSelect, kResize, kTitle };

  Item MakeItem(ListRow cells) const;
  void Measure(Item &item) const;
  int GetRowHeight() const { return row_height_; }
  int GetHeaderHeight() const;
  bool ShowsHeader() const;
  std::size_t GetLayoutColumnCount() const {
    return std::max<std::size_t>(columns_.size(), 1);
  }
  // Inside the outline and the bars: the header, then the rows.
  Rectangle GetHeaderArea() const;
  // Where the rows show. Canvas coordinates.
  Rectangle GetRowArea() const;
  // Where the column starts, scrolled. Canvas coordinates.
  int GetColumnX(std::size_t column) const;
  // The column whose right edge is at `p` on the header, give or take.
  std::optional<std::size_t> DividerAt(Point p) const;
  // The column whose title is at `p`.
  std::optional<std::size_t> TitleAt(Point p) const;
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
  std::optional<std::size_t> FindKeyTarget(Key key) const;
  // Sideways. False if there is nothing to scroll.
  bool ScrollWithKey(Key key, bool pressed);
  // Selects the item that what was typed so far, with this character, leads to.
  void OnTyped(char32_t c, std::uint32_t time_msec);
  // The next item starting with `prefix`, from `from` on and around.
  std::optional<std::size_t> FindPrefix(const std::string &prefix,
                                        std::size_t from) const;

  bool OnHeaderPress(const Input &input);

  void DrawHeader(Canvas &cv) const;
  void DrawRow(Canvas &cv, Rectangle const &area, std::size_t index) const;

  std::vector<Item> items_;
  std::vector<Column> columns_;
  std::vector<int> column_widths_; // as they are laid out, at least one
  mutable std::vector<TextCache> titles_;
  bool header_visible_ = true;
  int row_height_ = 0;

  Drag drag_ = Drag::kNone;
  std::size_t drag_column_ = 0;
  int drag_start_x_ = 0, drag_start_width_ = 0; // resizing
  bool title_pressed_ = false; // the pointer is on the title held
  // The row the keyboard is on: the selected one, or where that was. 0 if
  // there are no items.
  std::size_t current_ = 0;

  ListScroller scroller_; // a child; input it doesn't use comes to us
  bool outlined_ = true;
  TypeAhead type_ahead_;

  std::function<void(std::size_t)> on_select_, on_open_;
  std::function<void(Point)> on_menu_;
  std::function<void(std::size_t)> on_column_click_;
};

} // namespace NC::Winland::Draw::Controls

#endif
