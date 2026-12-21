#include "icon_view.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace NC::Winland::Draw::Controls {

using IconMetrics::kCellWidth;

namespace {

// How far (pixels) the pointer moves before a press turns into a drag.
constexpr int kDragDistance = 4;

} // namespace

// ---- Items -----------------------------------------------------------------

std::size_t IconView::AddItem(std::string label,
                              std::shared_ptr<const Buffer> icon,
                              std::function<void()> on_open) {
  items_.emplace_back(std::move(label), std::move(icon), std::move(on_open));
  order_.Append();
  RequestRedraw();
  NotifyPreferredSizeChanged();
  return items_.size() - 1;
}

void IconView::RemoveItem(std::size_t index) {
  if (index >= items_.size()) {
    return;
  }
  items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(index));
  order_.Remove(index);
  NoteItemRemoved(index);
  EndDrag();
  RequestRedraw();
  NotifyPreferredSizeChanged();
}

void IconView::Clear() {
  items_.clear();
  order_.Clear();
  NoteItemsReset();
  EndDrag();
  RequestRedraw();
  NotifyPreferredSizeChanged();
}

const std::string &IconView::GetLabel(std::size_t index) const {
  return items_.at(index).GetLabel();
}

void IconView::SetLabel(std::size_t index, std::string label) {
  items_.at(index).SetLabel(std::move(label));
  RequestRedraw();
}

void IconView::SetIcon(std::size_t index, std::shared_ptr<const Buffer> icon) {
  items_.at(index).SetIcon(std::move(icon));
  RequestRedraw();
}

void IconView::SetOnMenu(std::size_t index,
                         std::function<void(Point cursor)> on_menu) {
  items_.at(index).SetOnMenu(std::move(on_menu));
}

void IconView::SetKey(std::size_t index, const void *key) {
  items_.at(index).SetKey(key);
}

std::optional<std::size_t> IconView::FindKey(const void *key) const {
  for (std::size_t i = 0; key && i < items_.size(); ++i) {
    if (items_[i].GetKey() == key) {
      return i;
    }
  }
  return std::nullopt;
}

void IconView::SetSelected(std::optional<std::size_t> index) {
  if (StoreSelected(index)) {
    selected_by_user_ = false;
    RequestRedraw();
  }
}

void IconView::SelectByUser(std::optional<std::size_t> index) {
  SetSelected(index);
  if (!GetSelected()) {
    return;
  }
  SetAndRedraw(selected_by_user_, true); // the label may get longer
  if (on_select_) {
    on_select_();
  }
}

bool IconView::ShowsFullLabel(std::size_t index) const {
  return selected_by_user_ && ShowsSelected(index);
}

void IconView::OnWindowActiveChanged() {
  if (GetSelected()) {
    RequestRedraw();
  }
}

void IconView::SetTextColor(ThemeColor color) {
  text_color_ = color;
  RequestRedraw();
}

// ---- Layout ----------------------------------------------------------------

void IconView::SetLayout(Layout layout) {
  if (layout != layout_) {
    EndDrag();
    layout_ = layout;
    RequestRedraw();
    NotifyPreferredSizeChanged();
  }
}

void IconView::OnFontChanged() {
  NotifyPreferredSizeChanged(); // cells are as high as the font needs
}

int IconView::GetCellHeight() const {
  return IconMetrics::GetCellHeight(GetLineHeight());
}

Size IconView::GetCellSize() const {
  return MakeSize(kCellWidth, GetCellHeight());
}

Size IconView::GetPreferredSize(Size available) const {
  if (layout_ == Layout::kFree) {
    return available;
  }
  const Size used = GetGridFor(available).GetUsedSize(items_.size());
  return {std::max(available.width, used.width),
          std::max(available.height, used.height)};
}

IconGrid IconView::GetGridFor(Size size) const {
  IconGrid::Order order = IconGrid::Order::kColumns; // kFree too
  if (layout_ == Layout::kRows) {
    order = IconGrid::Order::kRows;
  } else if (layout_ == Layout::kRowsUp) {
    order = IconGrid::Order::kRowsUp;
  }
  return IconGrid(size, GetCellHeight(), order);
}

CellPosition IconView::GetCellPosition(std::size_t index) const {
  const Point abs = GetAbsolutePosition();
  const IconGrid grid = GetGrid();
  if (layout_ == Layout::kFree) {
    const Point position = GetItemPosition(index);
    const Point shown = grid.ClampToView(position.x, position.y);
    return {abs.x + shown.x, abs.y + shown.y};
  }
  if (IsDraggedOffGrid(index)) {
    return {abs.x + drag_->position.x, abs.y + drag_->position.y};
  }
  const CellPosition slot = grid.GetSlotPosition(order_.GetSlot(index));
  return {abs.x + slot.x, abs.y + slot.y};
}

// ---- Positions -------------------------------------------------------------

Point IconView::GetItemPosition(std::size_t index) const {
  const IconItem &item = items_.at(index);
  if (!item.GetPosition()) {
    PlaceItems();
  }
  return item.GetPosition().value_or(Point{0, 0});
}

void IconView::SetItemPosition(std::size_t index, Point position) {
  IconItem &item = items_.at(index);
  if (item.GetPosition() == position) {
    return;
  }
  item.SetPosition(position);
  if (layout_ == Layout::kFree) {
    RequestRedraw();
  }
}

void IconView::SetMovable(std::size_t index, bool movable) {
  items_.at(index).SetMovable(movable);
  if (!movable && drag_ && drag_->index == index) {
    EndDrag();
  }
}

void IconView::PlaceItems() const {
  if (GetSize().width == 0 || GetSize().height == 0) {
    return;
  }
  const IconGrid grid = GetGrid();
  // Slots once found taken stay taken, so each item goes on from the last.
  std::size_t slot = 0;
  for (IconItem &item : items_) {
    if (!item.GetPosition()) {
      item.SetPosition(FindFreePlace(grid, slot));
    }
  }
}

Point IconView::FindFreePlace(const IconGrid &grid, std::size_t &slot) const {
  while (true) {
    const CellPosition cell = grid.GetSlotPosition(slot++);
    // Past the right edge the view is full: pile up there.
    if (grid.IsPastRightEdge(cell)) {
      return grid.ClampToView(cell.x, cell.y);
    }
    const Point place = MakePoint(cell.x, cell.y);
    if (IsFree(grid, place)) {
      return place;
    }
  }
}

bool IconView::IsFree(const IconGrid &grid, Point p) const {
  for (const IconItem &item : items_) {
    if (item.GetPosition() && grid.Overlap(*item.GetPosition(), p)) {
      return false;
    }
  }
  return true;
}

// ---- Hit testing -----------------------------------------------------------

bool IconView::IsOnItem(std::size_t index, Point p) const {
  const CellPosition cell = GetCellPosition(index);
  const bool full_label = ShowsFullLabel(index);
  // Cheap first: the label is only wrapped for items near the point. A full
  // label may reach out of the cell.
  if (!full_label && (p.x < cell.x || p.x >= cell.x + kCellWidth ||
                      p.y < cell.y || p.y >= cell.y + GetCellHeight())) {
    return false;
  }
  return items_[index].HitTest(GetFont(), cell, full_label, p);
}

std::optional<std::size_t> IconView::ItemAt(Point p) const {
  if (!HitTest(p)) {
    return std::nullopt;
  }
  // Topmost first, as Draw stacks them: the selected one, then the last.
  if (GetSelected() && IsOnItem(*GetSelected(), p)) {
    return GetSelected();
  }
  for (std::size_t i = items_.size(); i-- > 0;) {
    if (IsOnItem(i, p)) {
      return i;
    }
  }
  return std::nullopt;
}

// ---- Dragging --------------------------------------------------------------

void IconView::StartDrag(std::size_t index, Point cursor) {
  // From where it shows, which may not be where it was put.
  const CellPosition cell = GetCellPosition(index);
  const Point position = MakePoint(cell.x, cell.y) - GetAbsolutePosition();
  drag_ = Drag{.index = index,
               .start_cursor = cursor,
               .start_position = position,
               .position = position,
               .moving = false};
  CapturePointer();
}

void IconView::UpdateDrag(Point cursor) {
  if (!drag_->moving) {
    if (GetDistance(cursor, drag_->start_cursor) < kDragDistance) {
      return;
    }
    drag_->moving = true;
    ResetDoubleClick(); // a press right after the drag is no double click
    if (on_drag_start_) {
      on_drag_start_();
    }
  }
  const Point start = drag_->start_position;
  const Point from = drag_->start_cursor;
  // In plain ints, so it can't wrap around before it is clamped.
  drag_->position = GetGrid().ClampToView(start.x + cursor.x - from.x,
                                          start.y + cursor.y - from.y);
  if (layout_ == Layout::kFree) {
    SetItemPosition(drag_->index, drag_->position);
  } else {
    RequestRedraw();
  }
}

void IconView::Drop() {
  if (IsDraggedOffGrid(drag_->index)) {
    order_.Move(drag_->index,
                GetGrid().GetNearestSlot(drag_->position, items_.size()));
  }
  EndDrag();
}

bool IconView::IsDraggedOffGrid(std::size_t index) const {
  return layout_ != Layout::kFree && drag_ && drag_->moving &&
         drag_->index == index;
}

void IconView::EndDrag() {
  if (drag_) {
    drag_.reset();
    ReleasePointer();
    RequestRedraw();
  }
}

void IconView::OnCaptureLost() {
  drag_.reset();
  RequestRedraw(); // on a grid, the item is back in its place
}

// ---- Input -----------------------------------------------------------------

bool IconView::OnMotion(const Input &input) {
  if (!drag_) {
    return false;
  }
  UpdateDrag(input.cursor);
  return true;
}

bool IconView::OnButton(const Input &input) {
  if (drag_) {
    if (input.IsRelease() && input.IsLeftButton()) {
      Drop();
    }
    return true; // other buttons do nothing meanwhile
  }
  if (!IsSelectPress(input)) {
    return false;
  }

  const auto index = ItemAt(input.cursor);
  SelectByUser(index);
  if (index && TakesFocus()) {
    Focus();
  }
  return input.IsLeftButton() ? OnLeftPress(index, input)
                              : OnRightPress(index, input);
}

bool IconView::OnLeftPress(std::optional<std::size_t> index,
                           const Input &input) {
  if (!index) {
    ResetDoubleClick();
    return true;
  }
  const IconItem &item = items_[*index];
  if (IsDoubleClick(*index, input)) {
    // A copy, as the callback may remove the item it belongs to.
    if (const auto on_open = item.GetOnOpen()) {
      on_open();
    }
    return true;
  }
  if (item.IsMovable()) {
    StartDrag(*index, input.cursor);
  }
  return true;
}

bool IconView::OnRightPress(std::optional<std::size_t> index,
                            const Input &input) {
  ResetDoubleClick();
  if (!index) {
    return false; // whoever is behind may open a menu
  }
  // A copy, as the callback may remove the item it belongs to.
  if (const auto on_menu = items_[*index].GetOnMenu()) {
    on_menu(input.cursor);
    return true;
  }
  return false;
}

bool IconView::OnKey(const Input &input) {
  const auto &key = input.args.key;
  if (!IsItemKey(input)) {
    return false;
  }
  if (IsEnterKey(key.keysym)) {
    if (!GetSelected()) {
      return false;
    }
    if (key.pressed && !drag_) {
      OpenSelected();
    }
    return true;
  }
  switch (key.keysym) {
  case XKB_KEY_Left:
  case XKB_KEY_Right:
  case XKB_KEY_Up:
  case XKB_KEY_Down:
  case XKB_KEY_Home:
  case XKB_KEY_End:
    if (key.pressed && !drag_) {
      SelectWithKey(key.keysym);
    }
    return true; // also where there is no item that way: the focus stays
  default:
    return false;
  }
}

bool IconView::OpenSelected() {
  if (!GetSelected()) {
    return false;
  }
  // A copy, as the callback may remove the item it belongs to.
  if (const auto on_open = items_[*GetSelected()].GetOnOpen()) {
    on_open();
  }
  return true;
}

void IconView::SelectWithKey(std::uint32_t keysym) {
  std::optional<std::size_t> next;
  if (keysym == XKB_KEY_End) {
    next = FindSlot(items_.size() - 1);
  } else if (keysym == XKB_KEY_Home || !GetSelected()) {
    next = FindSlot(0);
  } else if (keysym == XKB_KEY_Left || keysym == XKB_KEY_Right) {
    next = FindNeighbour(*GetSelected(), keysym == XKB_KEY_Left ? -1 : 1, 0);
  } else {
    next = FindNeighbour(*GetSelected(), 0, keysym == XKB_KEY_Up ? -1 : 1);
  }
  if (!next) {
    return;
  }
  ResetDoubleClick();
  SelectByUser(next);
  ScrollToItem(*next);
}

void IconView::ScrollToItem(std::size_t index) {
  const Point abs = GetAbsolutePosition();
  const CellPosition cell = GetCellPosition(index);
  ScrollIntoView(MakeRect(cell.x - abs.x, cell.y - abs.y, kCellWidth,
                          GetCellHeight()));
}

std::optional<std::size_t> IconView::FindNeighbour(std::size_t from, int dx,
                                                   int dy) const {
  const CellPosition start = GetCellPosition(from);
  std::optional<std::size_t> best;
  int best_score = 0;
  for (std::size_t i = 0; i < items_.size(); ++i) {
    const CellPosition cell = GetCellPosition(i);
    const int x = cell.x - start.x, y = cell.y - start.y;
    const int along = x * dx + y * dy;
    const int aside = std::abs(x * dy + y * dx);
    if (i == from || along <= 0) {
      continue;
    }
    // On a grid, only the same row or column. Elsewhere items are rarely quite
    // in line: anything more that way than to the side will do.
    if (layout_ == Layout::kFree ? aside > along : aside != 0) {
      continue;
    }
    const int score = along + 2 * aside;
    if (!best || score < best_score) {
      best = i;
      best_score = score;
    }
  }
  return best;
}

std::optional<std::size_t> IconView::FindSlot(std::size_t slot) const {
  for (std::size_t i = 0; i < items_.size(); ++i) {
    if (order_.GetSlot(i) == slot) {
      return i;
    }
  }
  return std::nullopt;
}

// ---- Drawing ---------------------------------------------------------------

void IconView::Draw(Canvas &cv) {
  const Rectangle clip = cv.GetClip();
  for (std::size_t i = 0; i < items_.size(); ++i) {
    if (GetSelected() != i) {
      DrawItem(cv, clip, i);
    }
  }
  // Above the others, where items overlap.
  if (GetSelected()) {
    DrawItem(cv, clip, *GetSelected());
  }
}

void IconView::DrawItem(Canvas &cv, Rectangle const &clip,
                        std::size_t index) const {
  // Compared as ints: far down a long list, cells are out of the range of
  // drawing coordinates.
  const CellPosition cell = GetCellPosition(index);
  if (cell.x < clip.x + clip.width && cell.x + kCellWidth > clip.x &&
      cell.y < clip.y + clip.height && cell.y + GetCellHeight() > clip.y) {
    items_[index].Draw(cv, GetFont(), cell, ShowsFullLabel(index),
                       ShowsSelected(index),
                       GetSelected() == index && HasFocus(),
                       Theme::Get().*text_color_);
  }
}

} // namespace NC::Winland::Draw::Controls
