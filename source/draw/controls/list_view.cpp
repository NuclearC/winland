#include "list_view.h"

#include "draw/controls/painting.h"
#include "draw/controls/text/ascii.h"
#include "draw/theme.h"

#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <utility>

namespace NC::Winland::Draw::Controls {
namespace {

// Around each cell in its row. The focus line goes there.
constexpr int kPaddingX = 3;
constexpr int kPaddingY = 1;

// A title's bevel: a pixel on each side.
constexpr int kBevel = 1;
// How near the line between two titles a press has to be to drag it.
constexpr int kDividerReach = 2;
constexpr int kMinColumnWidth = 2 * kPaddingX;

} // namespace

ListView::ListView() {
  scroller_.SetParent(this);
  column_widths_.assign(1, 0);
}

// ---- Items -----------------------------------------------------------------

void ListView::Measure(Item &item) const {
  const auto &font = GetFont();
  item.widths.resize(item.cells.size());
  item.height = 0;
  for (std::size_t i = 0; i < item.cells.size(); ++i) {
    const ListCell *cell = item.cells[i].get();
    item.widths[i] = cell ? cell->GetWidth(font) : 0;
    item.height = std::max(item.height, cell ? cell->GetHeight(font) : 0);
  }
}

ListView::Item ListView::MakeItem(ListRow cells) const {
  Item item{.cells = std::move(cells), .widths = {}, .height = 0};
  Measure(item);
  return item;
}

std::size_t ListView::AddRow(ListRow row) {
  InsertRow(items_.size(), std::move(row));
  return items_.size() - 1;
}

void ListView::InsertRow(std::size_t index, ListRow row) {
  index = std::min(index, items_.size());
  if (!items_.empty() && index <= current_) {
    ++current_;
  }
  items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(index),
                MakeItem(std::move(row)));
  NoteItemInserted(index);
  UpdateContentSize();
}

void ListView::RemoveItem(std::size_t index) {
  if (index >= items_.size()) {
    return;
  }
  items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(index));
  NoteItemRemoved(index);
  // Stays in place if it was this one, on the item that moved up.
  if (current_ > 0 && (index < current_ || current_ == items_.size())) {
    --current_;
  }
  UpdateContentSize();
}

void ListView::SetRows(std::vector<ListRow> rows) {
  items_.clear();
  items_.reserve(rows.size());
  for (ListRow &row : rows) {
    items_.push_back(MakeItem(std::move(row)));
  }
  NoteItemsReset();
  current_ = 0;
  type_ahead_.Reset();
  UpdateContentSize();
}

void ListView::SetItems(std::vector<std::string> texts) {
  std::vector<ListRow> rows;
  rows.reserve(texts.size());
  for (std::string &text : texts) {
    rows.push_back(MakeTextRow({std::move(text)}));
  }
  SetRows(std::move(rows));
}

ListCell *ListView::GetCell(std::size_t index, std::size_t column) const {
  const ListRow &cells = items_.at(index).cells;
  return column < cells.size() ? cells[column].get() : nullptr;
}

void ListView::SetCell(std::size_t index, std::size_t column,
                       ListCellPtr cell) {
  ListRow &cells = items_.at(index).cells;
  if (column >= cells.size()) {
    cells.resize(column + 1);
  }
  cells[column] = std::move(cell);
  NoteRowChanged(index);
}

void ListView::NoteRowChanged(std::size_t index) {
  Measure(items_.at(index));
  UpdateContentSize();
}

const std::string &ListView::GetText(std::size_t index) const {
  if (const ListCell *cell = GetCell(index, 0)) {
    return cell->GetText();
  }
  static const std::string empty;
  return empty;
}

// ---- Columns ---------------------------------------------------------------

void ListView::SetColumns(std::vector<Column> columns) {
  columns_ = std::move(columns);
  titles_.clear();
  titles_.resize(columns_.size());
  UpdateContentSize();
}

void ListView::SetColumnWidth(std::size_t column, int width) {
  columns_.at(column).width = width > 0 ? std::max(width, kMinColumnWidth) : 0;
  UpdateContentSize();
}

int ListView::GetColumnWidth(std::size_t column) const {
  return column < column_widths_.size() ? column_widths_[column] : 0;
}

void ListView::SetHeaderVisible(bool visible) {
  if (SetAndRedraw(header_visible_, visible)) {
    UpdateContentSize();
  }
}

// ---- Layout ----------------------------------------------------------------

bool ListView::ShowsHeader() const {
  return header_visible_ && !columns_.empty() && GetFont();
}

int ListView::GetHeaderHeight() const {
  return ShowsHeader() ? GetLineHeight() + 2 * (kPaddingY + kBevel) : 0;
}

Rectangle ListView::GetHeaderArea() const {
  const Rectangle content =
      Offset(scroller_.GetContentArea(), scroller_.GetAbsolutePosition());
  return MakeRect(content.x, content.y, content.width,
                  std::min<int>(GetHeaderHeight(), content.height));
}

Rectangle ListView::GetRowArea() const {
  const Rectangle content =
      Offset(scroller_.GetContentArea(), scroller_.GetAbsolutePosition());
  const int header = std::min<int>(GetHeaderHeight(), content.height);
  return MakeRect(content.x, content.y + header, content.width,
                  content.height - header);
}

int ListView::GetColumnX(std::size_t column) const {
  const auto end =
      column_widths_.begin() +
      static_cast<std::ptrdiff_t>(std::min(column, column_widths_.size()));
  return GetRowArea().x - scroller_.GetScrollX() +
         std::accumulate(column_widths_.begin(), end, 0);
}

std::optional<std::size_t> ListView::DividerAt(Point p) const {
  if (!ShowsHeader() || !Controls::Contains(GetHeaderArea(), p)) {
    return std::nullopt;
  }
  // From the right, so a column made very narrow can still be widened.
  for (std::size_t i = columns_.size(); i-- > 0;) {
    if (std::abs(p.x - GetColumnX(i + 1)) <= kDividerReach) {
      return i;
    }
  }
  return std::nullopt;
}

std::optional<std::size_t> ListView::TitleAt(Point p) const {
  if (!ShowsHeader() || !Controls::Contains(GetHeaderArea(), p)) {
    return std::nullopt;
  }
  for (std::size_t i = 0; i < columns_.size(); ++i) {
    if (p.x >= GetColumnX(i) && p.x < GetColumnX(i + 1)) {
      return i;
    }
  }
  return std::nullopt;
}

int ListView::RowAt(int y) const {
  const int height = std::max(1, GetRowHeight());
  const int offset = y - GetRowArea().y + scroller_.GetScrollY();
  return offset < 0 ? -1 : offset / height;
}

std::optional<std::size_t> ListView::ItemAt(Point p) const {
  if (!GetFont() || !Controls::Contains(GetRowArea(), p)) {
    return std::nullopt;
  }
  const auto row = static_cast<std::size_t>(RowAt(p.y));
  return row < items_.size() ? std::optional(row) : std::nullopt;
}

void ListView::SetOutlined(bool outlined) {
  if (SetAndRedraw(outlined_, outlined)) {
    PlaceScroller();
  }
}

void ListView::PlaceScroller() {
  const int line = outlined_ ? 1 : 0;
  const bool had_room = GetRowArea().height > 0;
  scroller_.SetBounds(Inset(MakeRect({0, 0}, GetSize()), line));
  if (!had_room && GetSelected()) {
    ScrollToRow(*GetSelected()); // it couldn't before
  }
}

void ListView::OnFontChanged() {
  for (Item &item : items_) {
    Measure(item);
  }
  UpdateContentSize();
}

void ListView::UpdateContentSize() {
  const auto &font = GetFont();
  const std::size_t count = GetLayoutColumnCount();

  // The columns: as set, or as wide as what is in them.
  column_widths_.assign(count, 0);
  int tallest = 0;
  for (const Item &item : items_) {
    tallest = std::max(tallest, item.height);
    for (std::size_t i = 0; i < std::min(count, item.widths.size()); ++i) {
      column_widths_[i] = std::max(column_widths_[i], item.widths[i]);
    }
  }
  for (std::size_t i = 0; i < count; ++i) {
    int &width = column_widths_[i];
    if (i < columns_.size() && columns_[i].width > 0) {
      width = columns_[i].width;
      continue;
    }
    if (i < columns_.size() && ShowsHeader()) {
      width = std::max(width, font->MeasureWidth(columns_[i].title));
    }
    width += 2 * kPaddingX;
  }

  row_height_ = font ? std::max(tallest, GetLineHeight()) + 2 * kPaddingY : 0;
  scroller_.GetVerticalBar().SetLineStep(std::max(1, row_height_));
  scroller_.SetContentSize(
      std::accumulate(column_widths_.begin(), column_widths_.end(), 0),
      static_cast<int>(items_.size()) * row_height_ + GetHeaderHeight());
  RequestRedraw();
}

void ListView::ScrollToRow(std::size_t index) {
  const Rectangle area = GetRowArea();
  const int height = GetRowHeight();
  if (area.height == 0 || height == 0) {
    return;
  }
  const int top = static_cast<int>(index) * height;
  const int scrolled = scroller_.GetScrollY();
  // If not even one row fits, its top shows.
  if (top < scrolled || height >= area.height) {
    scroller_.GetVerticalBar().ScrollTo(top);
  } else if (top + height > scrolled + area.height) {
    scroller_.GetVerticalBar().ScrollTo(top + height - area.height);
  }
}

// ---- Selection -------------------------------------------------------------

void ListView::SetSelected(std::optional<std::size_t> index) {
  StoreSelected(index);
  if (const auto selected = GetSelected()) {
    current_ = *selected;
    ScrollToRow(*selected);
  }
  RequestRedraw();
}

void ListView::SelectByUser(std::size_t index) {
  const bool changed = GetSelected() != index;
  SetSelected(index);
  // Whatever the list itself is in.
  const Rectangle area = GetRowArea();
  const Point start = ToLocal(TopLeft(area));
  const int top = static_cast<int>(index) * GetRowHeight();
  ScrollIntoView(MakeRect(start.x, start.y + top - scroller_.GetScrollY(),
                          area.width, GetRowHeight()));
  if (changed && on_select_) {
    on_select_(index);
  }
}

void ListView::Open(std::size_t index) {
  if (on_open_) {
    on_open_(index);
  }
}

// ---- Mouse -----------------------------------------------------------------

bool ListView::OnPreviewInput(const Input &input) {
  if (input.IsPress() && TakesFocus()) {
    Focus();
  }
  return false;
}

std::optional<PointerShape> ListView::GetPointerShape(Point cursor) const {
  return drag_ == Drag::kResize || (drag_ == Drag::kNone && DividerAt(cursor))
             ? PointerShape::kResizeHorizontal
             : PointerShape::kArrow;
}

bool ListView::OnMotion(const Input &input) {
  if (!HasPointerCapture()) {
    return true;
  }
  switch (drag_) {
  case Drag::kResize: {
    const int width = drag_start_width_ + input.cursor.x - drag_start_x_;
    SetColumnWidth(drag_column_, std::max(width, kMinColumnWidth));
    break;
  }
  case Drag::kTitle:
    SetAndRedraw(title_pressed_, TitleAt(input.cursor) == drag_column_);
    break;
  case Drag::kSelect:
    if (!items_.empty() && GetFont()) {
      // Above or below the list, the row just out of sight: that scrolls.
      const Rectangle area = GetRowArea();
      const int y = std::clamp<int>(input.cursor.y, area.y - 1,
                                    area.y + area.height);
      const int last = static_cast<int>(items_.size()) - 1;
      const auto row =
          static_cast<std::size_t>(std::clamp(RowAt(y), 0, last));
      if (GetSelected() != row) {
        ResetDoubleClick();
        SelectByUser(row);
      }
    }
    break;
  case Drag::kNone:
    break;
  }
  return true;
}

void ListView::OnCaptureLost() {
  drag_ = Drag::kNone;
  if (std::exchange(title_pressed_, false)) {
    RequestRedraw();
  }
}

bool ListView::OnHeaderPress(const Input &input) {
  ResetDoubleClick();
  if (!input.IsLeftButton()) {
    return false; // whoever is behind may open a menu
  }
  if (const auto divider = DividerAt(input.cursor)) {
    drag_ = Drag::kResize;
    drag_column_ = *divider;
    drag_start_x_ = input.cursor.x;
    drag_start_width_ = GetColumnWidth(*divider);
    CapturePointer();
  } else if (const auto title = TitleAt(input.cursor)) {
    drag_ = Drag::kTitle;
    drag_column_ = *title;
    title_pressed_ = true;
    CapturePointer();
    RequestRedraw();
  }
  return true;
}

bool ListView::OnButton(const Input &input) {
  if (HasPointerCapture()) {
    if (input.IsRelease() && input.IsLeftButton()) {
      const bool clicked = drag_ == Drag::kTitle && title_pressed_;
      const std::size_t column = drag_column_;
      ReleasePointer();
      OnCaptureLost(); // releasing doesn't call it
      if (clicked && on_column_click_) {
        on_column_click_(column);
      }
    }
    return true; // other buttons do nothing meanwhile
  }
  if (!IsSelectPress(input)) {
    return false;
  }

  type_ahead_.Reset();
  if (Controls::Contains(GetHeaderArea(), input.cursor)) {
    return OnHeaderPress(input);
  }
  const auto index = ItemAt(input.cursor);
  if (!index) {
    ResetDoubleClick();
    return input.IsLeftButton(); // whoever is behind may open a menu
  }
  if (input.IsRightButton()) {
    ResetDoubleClick();
    SelectByUser(*index);
    if (!on_menu_) {
      return false;
    }
    on_menu_(input.cursor);
    return true;
  }
  if (IsDoubleClick(*index, input)) {
    Open(*index);
    return true;
  }
  drag_ = Drag::kSelect;
  CapturePointer();
  SelectByUser(*index);
  return true;
}

// ---- Keyboard --------------------------------------------------------------

bool ListView::OnKey(const Input &input) {
  const Key key = input.GetKey();
  const bool pressed = input.args.key.pressed;
  if (!IsItemKey(input)) {
    return false;
  }
  if (const auto target = FindKeyTarget(key)) {
    if (pressed && !HasPointerCapture()) {
      type_ahead_.Reset();
      ResetDoubleClick();
      SelectByUser(*target);
    }
    return true;
  }
  if (key == Key::kEnter) {
    if (!GetSelected() || !on_open_) {
      return false;
    }
    if (pressed && !HasPointerCapture()) {
      Open(*GetSelected());
    }
    return true;
  }
  if (key == Key::kLeft || key == Key::kRight) {
    return ScrollWithKey(key, pressed);
  }
  const char32_t typed = input.GetTypedChar();
  if (typed && pressed) {
    OnTyped(typed, input.args.key.time_msec);
  }
  return typed != 0;
}

std::optional<std::size_t>
ListView::FindKeyTarget(Key key) const {
  const std::size_t last = items_.size() - 1;
  // All but a row of what shows, so one stays in sight to go on from.
  const int rows = GetRowArea().height / std::max(1, GetRowHeight());
  const auto page = static_cast<std::size_t>(std::max(1, rows - 1));
  // With none selected, the others first lead to the row marked already.
  const bool stay = !GetSelected();
  switch (key) {
  case Key::kHome:
    return 0;
  case Key::kEnd:
    return last;
  case Key::kUp:
    return stay ? current_ : current_ - std::min<std::size_t>(current_, 1);
  case Key::kDown:
    return stay ? current_ : std::min(current_ + 1, last);
  case Key::kPageUp:
    return stay ? current_ : current_ - std::min(current_, page);
  case Key::kPageDown:
    return stay ? current_ : std::min(current_ + page, last);
  default:
    return std::nullopt;
  }
}

bool ListView::ScrollWithKey(Key key, bool pressed) {
  ScrollBar &bar = scroller_.GetHorizontalBar();
  if (!bar.CanScroll()) {
    return false;
  }
  if (pressed) {
    bar.ScrollBy(key == Key::kLeft ? -bar.GetLineStep() : bar.GetLineStep());
  }
  return true;
}

void ListView::OnTyped(char32_t c, std::uint32_t time_msec) {
  const auto [prefix, from_next] = type_ahead_.Type(c, time_msec);
  if (prefix.empty()) {
    SelectByUser(current_);
    return;
  }
  const std::size_t from = from_next && GetSelected() ? current_ + 1 : current_;
  if (const auto found = FindPrefix(prefix, from)) {
    ResetDoubleClick();
    SelectByUser(*found);
  }
}

std::optional<std::size_t> ListView::FindPrefix(const std::string &prefix,
                                                std::size_t from) const {
  for (std::size_t i = 0; i < items_.size(); ++i) {
    const std::size_t index = (from + i) % items_.size();
    if (StartsWithIgnoringCase(GetText(index), prefix)) {
      return index;
    }
  }
  return std::nullopt;
}

void ListView::OnFocusChanged(bool has_focus) {
  type_ahead_.Reset();
  ItemView::OnFocusChanged(has_focus);
}

// ---- Drawing ---------------------------------------------------------------

void ListView::Draw(Canvas &cv) {
  DrawField(cv, GetAbsoluteBounds(), IsEnabled(), outlined_);
  if (!GetFont()) {
    return;
  }
  DrawHeader(cv);

  const Rectangle area = GetRowArea();
  if (area.width == 0 || area.height == 0) {
    return;
  }
  Canvas::ClipScope scope(cv, area);
  // Only the rows that show.
  const int end = RowAt(area.y + area.height - 1) + 1;
  const std::size_t count =
      std::min(items_.size(), static_cast<std::size_t>(end));
  for (auto i = static_cast<std::size_t>(RowAt(area.y)); i < count; ++i) {
    DrawRow(cv, area, i);
  }
}

void ListView::DrawHeader(Canvas &cv) const {
  const Rectangle area = GetHeaderArea();
  if (!ShowsHeader() || area.width == 0 || area.height == 0) {
    return;
  }
  const Theme &theme = Theme::Get();
  Canvas::ClipScope scope(cv, area);
  cv.FillRect(theme.face, area);

  const auto &font = GetFont();
  const Color &color = theme.GetTextColor(IsEnabled());
  // Past the last column, an empty title fills the rest.
  for (std::size_t i = 0; i <= columns_.size(); ++i) {
    const int x = GetColumnX(i);
    const int width = i < columns_.size() ? GetColumnWidth(i)
                                          : area.x + area.width - x;
    if (width <= 0) {
      continue;
    }
    const Rectangle box = MakeRect(x, area.y, width, area.height);
    const bool pressed =
        drag_ == Drag::kTitle && title_pressed_ && drag_column_ == i;
    // Pressed, the title moves a pixel down and right, like a button's label.
    const int shift = pressed ? 1 : 0;
    if (pressed) {
      cv.StrokeRect(theme.bevel_dark, box);
    } else {
      cv.HLine(theme.bevel_light, box.x, box.y, box.width);
      cv.VLine(theme.bevel_light, box.x, box.y, box.height);
      cv.HLine(theme.bevel_dark, box.x, box.y + box.height - 1, box.width);
      cv.VLine(theme.bevel_dark, box.x + box.width - 1, box.y, box.height);
    }
    if (i == columns_.size()) {
      break;
    }

    const Rectangle inside =
        MakeRect(x + kPaddingX + shift, area.y + kBevel + kPaddingY + shift,
                 width - 2 * kPaddingX, GetLineHeight());
    const auto *text = titles_[i].Get(font, columns_[i].title);
    if (!text) {
      continue;
    }
    Canvas::ClipScope title_scope(cv, Inset(box, kBevel));
    const int text_x = columns_[i].align == CellAlign::kRight
                           ? inside.x + inside.width -
                                 font->MeasureWidth(columns_[i].title)
                           : inside.x;
    cv.DrawMask(color, text->mask, static_cast<int16_t>(text_x - text->origin_x),
                inside.y);
  }
}

void ListView::DrawRow(Canvas &cv, Rectangle const &area,
                       std::size_t index) const {
  const Theme &theme = Theme::Get();
  const int height = GetRowHeight();
  const int y =
      area.y + static_cast<int>(index) * height - scroller_.GetScrollY();
  // The row reaches across the list, wherever that is scrolled to sideways.
  const Rectangle row = MakeRect(area.x, y, area.width, height);

  const bool selected = IsEnabled() && ShowsSelected(index);
  if (selected) {
    cv.FillRect(theme.selection, row);
  }
  const Color &color = theme.GetTextColor(IsEnabled(), selected);
  const Item &item = items_[index];
  const std::size_t columns = GetLayoutColumnCount();
  for (std::size_t i = 0; i < std::min(columns, item.cells.size()); ++i) {
    const ListCell *cell = item.cells[i].get();
    if (!cell) {
      continue;
    }
    const int x = GetColumnX(i);
    // Without columns, the one there is reaches as far as the list does.
    const int width = columns_.empty()
                          ? std::max(GetColumnWidth(0), area.x + area.width - x)
                          : GetColumnWidth(i);
    const Rectangle bounds = MakeRect(x + kPaddingX, y + kPaddingY,
                                      width - 2 * kPaddingX,
                                      height - 2 * kPaddingY);
    if (bounds.width == 0) {
      continue;
    }
    Canvas::ClipScope scope(cv, bounds);
    if (cv.IsClipEmpty()) {
      continue;
    }
    cell->Draw(CellPaint{.cv = cv,
                         .bounds = bounds,
                         .font = GetFont(),
                         .text_color = color,
                         .align = i < columns_.size() ? columns_[i].align
                                                      : CellAlign::kLeft,
                         .selected = selected,
                         .enabled = IsEnabled()});
  }
  if (index == current_ && HasFocus()) {
    DrawFocusRect(cv, color, row);
  }
}

} // namespace NC::Winland::Draw::Controls
