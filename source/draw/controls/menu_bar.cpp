#include "menu_bar.h"

#include "draw/controls/frame.h"
#include "draw/theme.h"

#include <algorithm>
#include <functional>
#include <utility>

#include <xkbcommon/xkbcommon-keysyms.h>

namespace NC::Winland::Draw::Controls {
namespace {

// ---- Metrics (pixels) ------------------------------------------------------

// Above and below each title's text. With the 16px system font the titles
// are then as tall as a frame's caption, so a maximized child's caption
// buttons keep their size in the bar.
constexpr int kTitlePaddingY = 1;
constexpr int kLine = 1; // the black line under the bar

// ---- Child frames ----------------------------------------------------------

// Appends the active child frames in `parent` that have a system menu, however
// deep: each comes before the ones inside it.
void CollectActiveChildren(const Control &parent, std::vector<Frame *> &found) {
  for (Control *child : parent.GetChildren()) {
    if (!child->IsVisible()) {
      continue;
    }
    if (auto *frame = dynamic_cast<Frame *>(child)) {
      if (!frame->IsActive() || !frame->GetFlags().HasAny(FrameFlag::kChild)) {
        continue;
      }
      if (frame->GetFlags().HasAny(FrameFlag::kMenu)) {
        found.push_back(frame);
      }
    }
    CollectActiveChildren(*child, found);
  }
}

} // namespace

MenuBar::MenuBar() = default;

// The titles (and their menus) are destroyed before the Control part,
// detaching themselves; an open menu just disappears.
MenuBar::~MenuBar() {
  LeaveStop(); // a frame selected here may outlive us
}

// ---- Titles ----------------------------------------------------------------

Menu &MenuBar::AddMenu(std::string text) {
  MenuTitle &title =
      *titles_.emplace_back(std::make_unique<MenuTitle>(std::move(text)));
  title.SetFont(GetFont());
  title.SetParent(this);

  Menu &menu = title.GetMenu();
  menu.SetOnClose(std::bind_front(&MenuBar::OnMenuClosed, this, &title));
  menu.SetInputFilter(std::bind_front(&MenuBar::FilterMenuInput, this));

  Layout();
  return menu;
}

Menu &MenuBar::GetMenu(size_t index) { return titles_.at(index)->GetMenu(); }

void MenuBar::SetMenuEnabled(size_t index, bool enabled) {
  if (index >= titles_.size()) {
    return;
  }
  MenuTitle *title = titles_[index].get();
  if (!enabled && open_ == title) {
    CloseMenu();
  }
  if (!enabled && selected_ && selected_->title == title) {
    LeaveStop();
  }
  title->SetEnabled(enabled);
}

// ---- Opening and closing ---------------------------------------------------

bool MenuBar::OpenMenu(size_t index) {
  return index < titles_.size() && Open(titles_[index].get());
}

void MenuBar::CloseMenu() {
  if (open_) {
    open_->GetMenu().Close(); // its close callback clears open_
  }
}

bool MenuBar::Open(MenuTitle *title) {
  if (!title->IsSelectable()) {
    return false;
  }
  if (title == open_) {
    return true;
  }

  // Switch over before opening: the new menu taking the pointer capture
  // closes the old one, whose close callback must then leave things alone.
  MenuTitle *previous = open_;
  SwitchHighlight(open_, title);

  const int bottom = GetAbsolutePosition().y + GetSize().height;
  title->GetMenu().Open(*this,
                        MakePoint(title->GetAbsolutePosition().x, bottom));

  // Opening the new menu took the capture from the old one, which closed
  // it; close it here too in case it wasn't holding the capture.
  if (previous) {
    previous->GetMenu().Close();
  }
  return true;
}

void MenuBar::OnMenuClosed(MenuTitle *title) {
  // Not when it closed because another title's menu took over.
  if (open_ == title) {
    SwitchHighlight(open_, nullptr);
    if (std::exchange(opened_with_key_, false)) {
      SetShowMnemonics(false);
    }
  }
}

// ---- Layout ----------------------------------------------------------------

void MenuBar::OnFontChanged() {
  for (const auto &title : titles_) {
    title->SetFont(GetFont());
  }
  Layout();
}

uint16_t MenuBar::GetPreferredHeight() const {
  return static_cast<uint16_t>(GetLineHeight() + 2 * kTitlePaddingY + kLine);
}

void MenuBar::SetReservedEnds(int left, int right) {
  if (left == reserved_left_ && right == reserved_right_) {
    return;
  }
  reserved_left_ = left;
  reserved_right_ = right;
  Layout();
  RequestRedraw();
}

int MenuBar::GetTitleHeight() const {
  return std::max(0, GetSize().height - kLine);
}

void MenuBar::Layout() {
  const int height = GetTitleHeight();
  int x = reserved_left_;
  for (const auto &title : titles_) {
    if (!title->IsVisible()) {
      continue;
    }
    const int width = title->GetPreferredWidth();
    title->SetBounds(MakePoint(x, 0), MakeSize(width, height));
    x += width;
  }
}

// ---- Input -----------------------------------------------------------------

bool MenuBar::OnButton(const Input &input) {
  if (input.IsPress() && input.IsLeftButton()) {
    if (MenuTitle *title = FindEntryAt(titles_, input.cursor)) {
      Open(title);
    }
  }
  return true;
}

bool MenuBar::OnKey(const Input &input) {
  if (selected_) {
    return OnStopKey(input);
  }
  if (!IsWindowActive()) {
    return false;
  }
  if (IsAltTap(input)) {
    auto *first = FindNextSelectable<MenuTitle>(titles_, nullptr, 1);
    if (!first) {
      return false;
    }
    SelectStop({.title = first});
    return true;
  }
  const auto &key = input.args.key;
  if (key.pressed &&
      (key.modifiers & KeyModifier::kShortcut) == KeyModifier::kAlt) {
    if (auto *title = FindMnemonic<MenuTitle>(titles_, nullptr, key.keysym)) {
      OpenWithKey({.title = title});
      return true;
    }
  }
  return false;
}

bool MenuBar::OnStopKey(const Input &input) {
  if (IsAltTap(input)) {
    LeaveStop();
    return true;
  }
  if (!input.IsKeyPress() || input.IsAltKey()) {
    return true;
  }
  const Stop stop = *selected_;
  const auto &key = input.args.key;
  const bool sideways =
      key.keysym == XKB_KEY_Left || key.keysym == XKB_KEY_Right;
  if (stop.IsWindowMenu() && !sideways) {
    // That menu may be closed by now, which we aren't told: don't hold on to
    // the keyboard.
    LeaveStop();
    return key.keysym == XKB_KEY_Escape;
  }
  if (auto *title = FindMnemonic<MenuTitle>(titles_, stop.title, key.keysym)) {
    OpenWithKey({.title = title});
    return true;
  }
  if (input.HasShortcutModifier()) {
    LeaveStop();
    return false; // a shortcut, e.g. Alt+F4
  }
  switch (key.keysym) {
  case XKB_KEY_Left:
  case XKB_KEY_Right: {
    const Stop next = GetNextStop(stop, key.keysym == XKB_KEY_Left ? -1 : 1);
    // The window's menu has nothing of ours to highlight, so it is always
    // opened, and the one after it too.
    if (stop.IsWindowMenu() || next.IsWindowMenu()) {
      OpenWithKey(next);
    } else {
      SelectStop(next);
    }
    break;
  }
  case XKB_KEY_Down:
  case XKB_KEY_Up:
  case XKB_KEY_Return:
  case XKB_KEY_KP_Enter:
    OpenWithKey(stop);
    break;
  case XKB_KEY_Escape:
    LeaveStop();
    break;
  default:
    break;
  }
  return true;
}

std::vector<MenuBar::Stop> MenuBar::GetStops() const {
  std::vector<Stop> stops;
  auto *around = dynamic_cast<Frame *>(GetParent());
  if (around && around->GetFlags().HasAny(FrameFlag::kMenu)) {
    stops.push_back({.frame = around});
  } else if (!around && on_open_window_menu_) {
    stops.push_back({});
  }
  if (const Control *parent = GetParent()) {
    std::vector<Frame *> frames;
    CollectActiveChildren(*parent, frames);
    for (Frame *frame : frames) {
      stops.push_back({.frame = frame});
    }
  }
  for (const auto &title : titles_) {
    if (title->IsSelectable()) {
      stops.push_back({.title = title.get()});
    }
  }
  return stops;
}

MenuBar::Stop MenuBar::GetNextStop(Stop const &from, int direction) const {
  const auto stops = GetStops();
  const auto it = std::ranges::find(stops, from);
  if (it == stops.end()) {
    return from;
  }
  const int count = static_cast<int>(stops.size());
  const int index = static_cast<int>(it - stops.begin());
  return stops[static_cast<size_t>((index + direction + count) % count)];
}

void MenuBar::SetStopHighlighted(Stop const &stop, bool highlighted) {
  if (stop.title) {
    stop.title->SetHighlighted(highlighted);
  } else if (stop.frame) {
    stop.frame->SetSelectingBar(highlighted ? this : nullptr);
  }
}

void MenuBar::SelectStop(Stop const &stop) {
  if (selected_) {
    SetStopHighlighted(*selected_, false);
  }
  selected_ = stop;
  SetStopHighlighted(stop, true);
  SetShowMnemonics(true);
  CaptureKeys();
}

void MenuBar::LeaveStop() {
  if (selected_) {
    SetStopHighlighted(*std::exchange(selected_, std::nullopt), false);
    SetShowMnemonics(false);
    ReleaseKeys();
  }
}

void MenuBar::OpenWithKey(Stop const &stop) {
  LeaveStop(); // the open menu takes the keys
  if (stop.frame) {
    CloseMenu();
    stop.frame->OpenSystemMenu(true);
  } else if (!stop.title) {
    CloseMenu();
    SelectStop(stop); // the keys still come here
    if (on_open_window_menu_) {
      on_open_window_menu_();
    }
  } else if (Open(stop.title)) {
    stop.title->GetMenu().HighlightFirst();
    opened_with_key_ = true;
    SetShowMnemonics(true);
  }
}

bool MenuBar::OnSystemMenuKey(Frame &frame, std::uint32_t keysym) {
  const Stop stop{.frame = &frame};
  switch (keysym) {
  case XKB_KEY_Left:
  case XKB_KEY_Right:
    frame.GetSystemMenu().Close();
    OpenWithKey(GetNextStop(stop, keysym == XKB_KEY_Left ? -1 : 1));
    return true;
  case XKB_KEY_Escape:
    frame.GetSystemMenu().Close();
    SelectStop(stop);
    return true;
  default:
    return false;
  }
}

void MenuBar::ForgetFrame(const Frame &frame) {
  if (selected_ && selected_->frame == &frame) {
    selected_.reset(); // its box may be gone already
    SetShowMnemonics(false);
    ReleaseKeys();
  }
}

void MenuBar::OnWindowActiveChanged() {
  if (!IsWindowActive()) {
    LeaveStop(); // an open menu closes by itself
  }
}

bool MenuBar::FilterMenuInput(const Input &input) {
  if (!open_) {
    return false;
  }
  if (input.type == InputType::kKey) {
    return FilterMenuKey(input);
  }
  // The wheel does nothing here. Pointer input off the bar is the menu's
  // business.
  if (input.type == InputType::kScroll || !HitTest(input.cursor)) {
    return false;
  }
  return input.type == InputType::kMotion ? FilterMenuMotion(input)
                                          : FilterMenuButton(input);
}

bool MenuBar::FilterMenuMotion(const Input &input) {
  MenuTitle *title = FindEntryAt(titles_, input.cursor);
  // Otherwise the menu gets it, and drops its highlight.
  return title && title != open_ && Open(title);
}

bool MenuBar::FilterMenuButton(const Input &input) {
  // Releasing on the bar (e.g. the press that opened the menu, dragged along
  // the titles) leaves the menu open.
  if (input.IsRelease()) {
    return true;
  }
  MenuTitle *title = FindEntryAt(titles_, input.cursor);
  if (title == open_) {
    CloseMenu(); // pressing the open title again toggles it shut
    return true;
  }
  // Elsewhere on the bar, the menu closes as usual.
  return title && Open(title);
}

bool MenuBar::FilterMenuKey(const Input &input) {
  if (!input.IsKeyPress()) {
    // Releasing the Alt of Alt+F: whoever tracks it has just hidden them.
    if (input.IsAltKey() && opened_with_key_ && !IsAltTap(input)) {
      SetShowMnemonics(true);
    }
    return false;
  }
  const std::uint32_t keysym = input.args.key.keysym;
  if (keysym == XKB_KEY_Escape) {
    MenuTitle *title = open_;
    CloseMenu();
    SelectStop({.title = title});
    return true;
  }
  if (keysym != XKB_KEY_Left && keysym != XKB_KEY_Right) {
    return false;
  }
  const int direction = keysym == XKB_KEY_Left ? -1 : 1;
  OpenWithKey(GetNextStop({.title = open_}, direction));
  return true;
}

// ---- Drawing ---------------------------------------------------------------

void MenuBar::Draw(Canvas &cv) {
  const Rectangle bounds = GetAbsoluteBounds();
  if (bounds.width == 0 || bounds.height == 0) {
    return;
  }
  cv.FillRect(Theme::Get().window, bounds);
  cv.FillRect(Theme::Get().line,
              MakeRect(bounds.x, bounds.y + bounds.height - kLine, bounds.width,
                       kLine));
}

} // namespace NC::Winland::Draw::Controls
