#include "list_view.h"

#include "draw/controls/painting.h"
#include "draw/controls/text/ascii.h"
#include "draw/theme.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <utility>

namespace NC::Winland::Draw::Controls {
namespace {

// Around the text in its row. The focus line goes there.
constexpr int kPaddingX = 3;
constexpr int kPaddingY = 1;

} // namespace

ListView::ListView() { scroller_.SetParent(this); }

// ---- Items -----------------------------------------------------------------

ListView::Item ListView::MakeItem(std::string text) const {
  const int width = GetFont() ? GetFont()->MeasureWidth(text) : 0;
  return {.text = std::move(text), .width = width, .rendered = {}};
}

std::size_t ListView::AddItem(std::string text) {
  InsertItem(items_.size(), std::move(text));
  return items_.size() - 1;
}

void ListView::InsertItem(std::size_t index, std::string text) {
  index = std::min(index, items_.size());
  if (!items_.empty() && index <= current_) {
    ++current_;
  }
  items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(index),
                MakeItem(std::move(text)));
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

void ListView::SetItems(std::vector<std::string> texts) {
  items_.clear();
  items_.reserve(texts.size());
  for (std::string &text : texts) {
    items_.push_back(MakeItem(std::move(text)));
  }
  NoteItemsReset();
  current_ = 0;
  type_ahead_.Reset();
  UpdateContentSize();
}

void ListView::SetText(std::size_t index, std::string text) {
  items_.at(index) = MakeItem(std::move(text));
  UpdateContentSize();
}

// ---- Layout ----------------------------------------------------------------

int ListView::GetRowHeight() const {
  return GetFont() ? GetLineHeight() + 2 * kPaddingY : 0;
}

Rectangle ListView::GetRowArea() const {
  return Offset(scroller_.GetContentArea(), scroller_.GetAbsolutePosition());
}

int ListView::RowAt(int y) const {
  const int height = GetRowHeight();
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
  const bool had_room = scroller_.GetContentArea().height > 0;
  scroller_.SetBounds(Inset(MakeRect({0, 0}, GetSize()), line));
  if (!had_room && GetSelected()) {
    ScrollToRow(*GetSelected()); // it couldn't before
  }
}

void ListView::OnFontChanged() {
  for (Item &item : items_) {
    item.width = GetFont() ? GetFont()->MeasureWidth(item.text) : 0;
  }
  scroller_.GetVerticalBar().SetLineStep(GetRowHeight());
  UpdateContentSize();
}

void ListView::UpdateContentSize() {
  int width = 0;
  for (const Item &item : items_) {
    width = std::max(width, item.width);
  }
  scroller_.SetContentSize(width + 2 * kPaddingX,
                           static_cast<int>(items_.size()) * GetRowHeight());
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

bool ListView::OnMotion(const Input &input) {
  if (HasPointerCapture() && !items_.empty() && GetFont()) {
    // Above or below the list, the row just out of sight: that scrolls.
    const Rectangle area = GetRowArea();
    const int y = std::clamp<int>(input.cursor.y, area.y - 1,
                                  area.y + area.height);
    const int last = static_cast<int>(items_.size()) - 1;
    const auto row = static_cast<std::size_t>(std::clamp(RowAt(y), 0, last));
    if (GetSelected() != row) {
      ResetDoubleClick();
      SelectByUser(row);
    }
  }
  return true;
}

bool ListView::OnButton(const Input &input) {
  if (HasPointerCapture()) {
    if (input.IsRelease() && input.IsLeftButton()) {
      ReleasePointer();
    }
    return true; // other buttons do nothing meanwhile
  }
  if (!IsSelectPress(input)) {
    return false;
  }

  type_ahead_.Reset();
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
  CapturePointer();
  SelectByUser(*index);
  return true;
}

// ---- Keyboard --------------------------------------------------------------

bool ListView::OnKey(const Input &input) {
  const auto &key = input.args.key;
  if (!IsItemKey(input)) {
    return false;
  }
  if (const auto target = FindKeyTarget(key.keysym)) {
    if (key.pressed && !HasPointerCapture()) {
      type_ahead_.Reset();
      ResetDoubleClick();
      SelectByUser(*target);
    }
    return true;
  }
  if (IsEnterKey(key.keysym)) {
    if (!GetSelected() || !on_open_) {
      return false;
    }
    if (key.pressed && !HasPointerCapture()) {
      Open(*GetSelected());
    }
    return true;
  }
  if (key.keysym == XKB_KEY_Left || key.keysym == XKB_KEY_Right) {
    return ScrollWithKey(key.keysym, key.pressed);
  }
  const char32_t typed = GetTypedChar(key.keysym);
  if (typed && key.pressed) {
    OnTyped(typed, key.time_msec);
  }
  return typed != 0;
}

std::optional<std::size_t>
ListView::FindKeyTarget(std::uint32_t keysym) const {
  const std::size_t last = items_.size() - 1;
  // All but a row of what shows, so one stays in sight to go on from.
  const int rows = GetRowArea().height / std::max(1, GetRowHeight());
  const auto page = static_cast<std::size_t>(std::max(1, rows - 1));
  // With none selected, the others first lead to the row marked already.
  const bool stay = !GetSelected();
  switch (FromKeypad(keysym)) {
  case XKB_KEY_Home:
    return 0;
  case XKB_KEY_End:
    return last;
  case XKB_KEY_Up:
    return stay ? current_ : current_ - std::min<std::size_t>(current_, 1);
  case XKB_KEY_Down:
    return stay ? current_ : std::min(current_ + 1, last);
  case XKB_KEY_Page_Up:
    return stay ? current_ : current_ - std::min(current_, page);
  case XKB_KEY_Page_Down:
    return stay ? current_ : std::min(current_ + page, last);
  default:
    return std::nullopt;
  }
}

bool ListView::ScrollWithKey(std::uint32_t keysym, bool pressed) {
  ScrollBar &bar = scroller_.GetHorizontalBar();
  if (!bar.CanScroll()) {
    return false;
  }
  if (pressed) {
    bar.ScrollBy(keysym == XKB_KEY_Left ? -bar.GetLineStep()
                                        : bar.GetLineStep());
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
    if (StartsWithIgnoringCase(items_[index].text, prefix)) {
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

  const Rectangle area = GetRowArea();
  if (!GetFont() || area.width == 0 || area.height == 0) {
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
  if (const auto *text = item.rendered.Get(GetFont(), item.text)) {
    const int x = area.x + kPaddingX - scroller_.GetScrollX() - text->origin_x;
    cv.DrawMask(color, text->mask, static_cast<int16_t>(x),
                static_cast<int16_t>(y + kPaddingY));
  }
  if (index == current_ && HasFocus()) {
    DrawFocusRect(cv, color, row);
  }
}

} // namespace NC::Winland::Draw::Controls
