#include "menu.h"

#include "draw/controls/menu/menu_metrics.h"
#include "draw/controls/menu/menu_separator.h"
#include "draw/theme.h"

#include <algorithm>
#include <iterator>

#include <xkbcommon/xkbcommon-keysyms.h>

namespace NC::Winland::Draw::Controls {
namespace {

// ---- Metrics (pixels) ------------------------------------------------------

constexpr int kBorder = 1;   // black outline around the items
constexpr int kShadow = 1;   // drop shadow right of and below the box
constexpr int kPaddingY = 1; // between the outline and the first / last item
constexpr int kMinimumWidth = 60; // of the items

} // namespace

Menu::Menu() {
  // Shown only while open.
  SetVisible(false);
}

// The items are destroyed before the Control part, detaching themselves. A
// menu destroyed while open just disappears: no close callback, since its
// owner is probably being destroyed too.
Menu::~Menu() = default;

// ---- Items -----------------------------------------------------------------

MenuItem &Menu::AddItem(std::string text, std::function<void()> on_click) {
  return AddItem(
      std::make_unique<MenuItem>(std::move(text), std::move(on_click)));
}

MenuItem &Menu::AddItem(std::unique_ptr<MenuItem> item) {
  MenuItem &ref = *item;
  ref.SetParent(this);
  items_.push_back(std::move(item));
  if (open_) {
    Layout();
  }
  return ref;
}

void Menu::AddSeparator() { AddItem(std::make_unique<MenuSeparator>()); }

void Menu::Clear() {
  if (open_) {
    return;
  }
  highlighted_ = nullptr;
  items_.clear();
}

void Menu::Truncate(size_t count) {
  if (count < items_.size()) {
    Close(); // also drops the highlight
    items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(count),
                 items_.end());
  }
}

// ---- Opening and closing ---------------------------------------------------

void Menu::Open(Control &context, Point position) {
  Control *root = context.GetRoot();
  if (root == this) {
    return;
  }

  // Into the root, above everything else. Before the capture: moving
  // between trees drops it.
  if (GetParent() != root) {
    SetParent(root);
  } else {
    BringToFront();
  }
  Layout();
  SetPosition(FitInArea(*root, position));

  // A surface of its own, so it shows above the windows.
  if (!GetSurface()) {
    if (auto surface = CreateSurface()) {
      SetSurface(std::move(surface));
    }
  }

  SetHighlight(nullptr);
  pointer_.Reset(position);
  open_ = true;
  SetVisible(true);
  CapturePointer();
}

void Menu::Close() {
  if (!open_) {
    return;
  }
  open_ = false;
  exit_keys_.clear();
  SetHighlight(nullptr);
  ReleasePointer();
  SetVisible(false);
  if (on_close_) {
    on_close_();
  }
}

void Menu::OnCaptureLost() { Close(); }

void Menu::OnWindowActiveChanged() {
  if (!IsWindowActive()) {
    Close();
  }
}

void Menu::Choose(MenuItem *item) {
  Close();
  item->Click();
}

// ---- Layout ----------------------------------------------------------------

Point Menu::FitInArea(const Control &root, Point position) const {
  int x = position.x;
  int y = position.y;
  // Shift it left / up where it would stick out.
  const Rectangle area = root.FindScreenAt(position).value_or(
      MakeRect(root.GetAbsolutePosition(), root.GetSize()));
  const Size size = GetSize();
  if (area.width > 0 && area.height > 0) {
    x = std::max<int>(area.x, std::min(x, area.x + area.width - size.width));
    y = std::max<int>(area.y, std::min(y, area.y + area.height - size.height));
  }
  const Point origin = root.GetAbsolutePosition();
  return MakePoint(x - origin.x, y - origin.y);
}

void Menu::OnFontChanged() {
  if (open_) {
    Layout(); // else when it opens
  }
}

void Menu::Layout() {
  int text_width = 0;
  int shortcut_width = 0;
  for (const auto &item : items_) {
    item->SetFont(GetFont());
    if (item->IsVisible()) {
      text_width = std::max(text_width, item->GetTextWidth());
      shortcut_width = std::max(shortcut_width, item->GetShortcutWidth());
    }
  }
  const int width = std::max(
      kMinimumWidth, MenuMetrics::kTextLeft + text_width +
                         MenuMetrics::GetShortcutColumnWidth(shortcut_width) +
                         MenuMetrics::kTextRight);

  int y = kBorder + kPaddingY;
  for (const auto &item : items_) {
    if (!item->IsVisible()) {
      continue;
    }
    const int height = item->GetPreferredHeight();
    item->SetBounds(MakePoint(kBorder, y), MakeSize(width, height));
    y += height;
  }

  SetSize(MakeSize(width + 2 * kBorder + kShadow,
                   y + kPaddingY + kBorder + kShadow));
}

Rectangle Menu::GetBox() const {
  const Rectangle bounds = GetAbsoluteBounds();
  return MakeRect(bounds.x, bounds.y, bounds.width - kShadow,
                  bounds.height - kShadow);
}

// ---- Highlight -------------------------------------------------------------

MenuItem *Menu::SelectableItemAt(Point p) const {
  MenuItem *item = FindEntryAt(items_, p);
  return item && item->IsSelectable() ? item : nullptr;
}

void Menu::SetHighlight(MenuItem *item) {
  SwitchHighlight(highlighted_, item);
}

void Menu::MoveHighlight(int direction) {
  if (MenuItem *item = FindNextSelectable(items_, highlighted_, direction)) {
    SetHighlight(item);
  }
}

void Menu::HighlightFirst() {
  SetHighlight(nullptr);
  MoveHighlight(+1);
}

// ---- Input -----------------------------------------------------------------

bool Menu::OnInput(const Input &input) {
  if (!open_) {
    return false;
  }
  if (input.IsKeyPress() &&
      std::ranges::contains(exit_keys_, input.args.key.keysym)) {
    Close();
    return false;
  }
  if (input_filter_ && input_filter_(input)) {
    return true;
  }
  return FontControl::OnInput(input);
}

bool Menu::OnMotion(const Input &input) {
  pointer_.Track(input, Controls::Contains(GetBox(), input.cursor));
  SetHighlight(SelectableItemAt(input.cursor));
  return true;
}

bool Menu::OnButton(const Input &input) {
  const bool inside = Controls::Contains(GetBox(), input.cursor);
  pointer_.Track(input, inside);
  MenuItem *item = SelectableItemAt(input.cursor);

  if (input.IsPress()) {
    if (inside) {
      SetHighlight(item);
    } else {
      Close(); // and the press goes no further
    }
    return true;
  }

  if (!pointer_.IsArmed()) {
    return true; // the press that opened the menu
  }
  if (item) {
    Choose(item);
  } else if (!inside && pointer_.HasEntered()) {
    Close();
  }
  return true;
}

bool Menu::OnKey(const Input &input) {
  if (IsAltTap(input)) {
    Close();
  }
  if (!input.IsKeyPress()) {
    return true;
  }
  const std::uint32_t keysym = input.args.key.keysym;
  if (IsEnterKey(keysym) || keysym == XKB_KEY_space) {
    if (highlighted_) {
      Choose(highlighted_);
    }
    return true;
  }
  switch (keysym) {
  case XKB_KEY_Escape:
    Close();
    break;
  case XKB_KEY_Up:
    MoveHighlight(-1);
    break;
  case XKB_KEY_Down:
    MoveHighlight(+1);
    break;
  default:
    OnMnemonic(keysym);
    break;
  }
  return true;
}

void Menu::OnMnemonic(std::uint32_t keysym) {
  MenuItem *item = FindMnemonic<MenuItem>(items_, highlighted_, keysym);
  if (!item) {
    return;
  }
  if (FindMnemonic<MenuItem>(items_, item, keysym) == item) {
    Choose(item); // the only one
  } else {
    SetHighlight(item);
  }
}

// ---- Drawing ---------------------------------------------------------------

void Menu::Draw(Canvas &cv) {
  const Rectangle box = GetBox();
  if (box.width == 0 || box.height == 0) {
    return;
  }

  cv.FillRect(Theme::Get().window, box);
  cv.StrokeRect(Theme::Get().line, box);

  // Shadow along the right and bottom edges, starting kShadow in from the
  // top-right and bottom-left corners. The rest of the surface stays clear.
  const Rectangle shadow[] = {
      MakeRect(box.x + box.width, box.y + kShadow, kShadow, box.height),
      MakeRect(box.x + kShadow, box.y + box.height, box.width - kShadow,
               kShadow),
  };
  cv.FillRects(Theme::Get().menu_shadow, shadow, std::size(shadow));
}

} // namespace NC::Winland::Draw::Controls
