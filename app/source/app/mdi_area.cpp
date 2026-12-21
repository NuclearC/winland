#include "app/mdi_area.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <cstddef>
#include <optional>

namespace NC::Winland::App {

namespace Controls = Draw::Controls;
using Controls::Frame;
using Controls::Size;

namespace {

// How far each cascaded window is from the one behind it.
constexpr int kCascadeStep = 23;

// Puts a window somewhere else, no smaller than it can be.
void Place(Frame &frame, int x, int y, int width, int height) {
  frame.Restore(); // in case it is maximized
  const Size min = Frame::GetMinimumSize();
  frame.SetBounds(Controls::MakeRect(x, y, std::max<int>(width, min.width),
                                     std::max<int>(height, min.height)));
}

} // namespace

MdiArea::MdiArea(Controls::MenuBar &menu_bar,
                 std::shared_ptr<const Draw::Buffer> icon)
    : menu_bar_(menu_bar), icon_(std::move(icon)),
      icons_(Controls::IconView::Layout::kRowsUp) {
  icons_.SetParent(this);
  icons_.SetOnSelect(std::bind_front(&MdiArea::Deactivate, this));
  workspace_.SetParent(this); // after the icons, so in front of them
  workspace_.SetOnViewportChanged(std::bind_front(&MdiArea::LayoutIcons, this));

  icon_menu_.AddItem("&Restore",
                     std::bind_front(&MdiArea::RestoreFromIcon, this));
  icon_menu_maximize_ = &icon_menu_.AddItem(
      "Ma&ximize", std::bind_front(&MdiArea::MaximizeFromIcon, this));
}

void MdiArea::SetIconFont(std::shared_ptr<Draw::Text::Font> font) {
  icons_.SetFont(std::move(font));
}

void MdiArea::OnFontChanged() { icon_menu_.SetFont(GetFont()); }

void MdiArea::SetOnClose(std::function<void(Frame &)> on_close) {
  if (on_close && !on_close_) {
    icon_menu_.AddSeparator();
    icon_menu_.AddItem("&Close",
                       std::bind_front(&MdiArea::CloseFromIcon, this));
  }
  on_close_ = std::move(on_close);
}

// ---- Windows ---------------------------------------------------------------

void MdiArea::Add(Frame &frame) {
  frames_.push_back(&frame);
  frame.SetParent(&workspace_);
  frame.SetMenuBarHost(&menu_bar_);
  frame.SetOnMinimize(
      std::bind_front(&MdiArea::Minimize, this, std::ref(frame)));
  frame.SetOnClose(std::bind_front(&MdiArea::Close, this, std::ref(frame)));
  frame.SetOnActiveChanged([this, &frame](bool active) {
    if (active) {
      icons_.SetSelected(std::nullopt);
    }
    if (on_active_changed_) {
      on_active_changed_(frame, active);
    }
  });
  if (GetSize().width > 0 && GetSize().height > 0) {
    PlaceNew(frame);
  } else {
    unplaced_.push_back(&frame);
  }
  Show(frame);
}

void MdiArea::Remove(Frame &frame) {
  std::erase(frames_, &frame);
  std::erase(unplaced_, &frame);
  if (icon_menu_frame_ == &frame) {
    icon_menu_.Close();
    icon_menu_frame_ = nullptr;
  }
  if (const auto index = icons_.FindKey(&frame)) {
    icons_.RemoveItem(*index);
  }
  const bool was_maximized = frame.IsInMenuBar();
  frame.SetOnActiveChanged(nullptr);
  frame.SetOnMinimize(nullptr);
  frame.SetOnClose(nullptr);
  frame.SetVisible(false); // gives the menu bar back
  frame.SetActive(false);
  frame.SetParent(nullptr);

  if (!GetActive()) {
    ActivateSome();
    // dont maximize the next window
    // if (Frame *next = GetActive(); next && was_maximized) {
    //  next->Maximize(); // in its place
    //}
  }
}

void MdiArea::Minimize(Frame &frame) {
  if (!frame.IsVisible()) {
    return;
  }
  const auto index =
      icons_.AddItem(frame.GetText(), icon_,
                     std::bind_front(&MdiArea::Show, this, std::ref(frame)));
  icons_.SetKey(index, &frame);
  icons_.SetOnMenu(
      index, std::bind_front(&MdiArea::OpenIconMenu, this, std::ref(frame)));

  frame.SetVisible(false);
  frame.SetActive(false);
  ActivateSome();
}

void MdiArea::ActivateSome() {
  if (const auto open = GetOpen(); !open.empty()) {
    open.back()->Activate();
  } else if (icons_.GetItemCount() > 0) {
    icons_.SetSelected(icons_.GetItemCount() - 1);
    icons_.Focus();
  }
}

void MdiArea::Show(Frame &frame) {
  if (const auto index = icons_.FindKey(&frame)) {
    icons_.RemoveItem(*index);
  }
  frame.SetVisible(true);
  frame.Activate();
}

void MdiArea::ShowNext() {
  const auto open = GetOpen();
  if (!open.empty()) {
    open.front()->Activate();
  }
}

void MdiArea::Close(Frame &frame) {
  if (on_close_) {
    on_close_(frame);
  } else {
    Minimize(frame);
  }
}

void MdiArea::UpdateLabel(Frame &frame) {
  if (const auto index = icons_.FindKey(&frame)) {
    icons_.SetLabel(*index, frame.GetText());
  }
}

void MdiArea::Deactivate() {
  if (Frame *frame = GetActive()) {
    frame->SetActive(false);
  }
}

Frame *MdiArea::GetActive() const {
  const auto it = std::ranges::find_if(frames_, [](const Frame *frame) {
    return frame->IsVisible() && frame->IsActive();
  });
  return it != frames_.end() ? *it : nullptr;
}

Frame *MdiArea::GetMaximized() const {
  const auto it = std::ranges::find_if(
      frames_, [](const Frame *frame) { return frame->IsInMenuBar(); });
  return it != frames_.end() ? *it : nullptr;
}

std::vector<Frame *> MdiArea::GetOpen() const {
  std::vector<Frame *> open;
  for (Control *child : workspace_.GetChildren()) {
    auto *frame = dynamic_cast<Frame *>(child);
    if (frame && frame->IsVisible()) {
      open.push_back(frame);
    }
  }
  return open;
}

// ---- The icons' menu -------------------------------------------------------

void MdiArea::OpenIconMenu(Frame &frame, Controls::Point cursor) {
  icon_menu_frame_ = &frame;
  icon_menu_maximize_->SetEnabled(frame.CanMaximize());
  icon_menu_.Open(*this, cursor);
}

void MdiArea::RestoreFromIcon() { Show(*icon_menu_frame_); }

void MdiArea::MaximizeFromIcon() {
  Show(*icon_menu_frame_);
  icon_menu_frame_->Maximize();
}

void MdiArea::CloseFromIcon() { Close(*icon_menu_frame_); }

// ---- Input -----------------------------------------------------------------

bool MdiArea::OnKey(const Controls::Input &input) {
  const auto &key = input.args.key;
  if (!input.IsKeyPress() || key.modifiers != Controls::KeyModifier::kCtrl) {
    return false;
  }
  switch (key.keysym) {
  case XKB_KEY_F4:
    if (Frame *frame = GetActive()) {
      frame->RequestClose();
    }
    return true;
  case XKB_KEY_F6:
  case XKB_KEY_Tab:
    ShowNext();
    return true;
  default:
    return false;
  }
}

// ---- Arranging -------------------------------------------------------------

void MdiArea::OnResized() {
  workspace_.SetBounds(Controls::MakeRect({0, 0}, GetSize()));
  LayoutIcons();
  if (GetSize().width > 0 && GetSize().height > 0) {
    // The minimized ones too, so they have a place to go back to.
    for (Frame *frame : std::exchange(unplaced_, {})) {
      PlaceNew(*frame);
    }
  }
}

void MdiArea::LayoutIcons() {
  // All of the workspace but its scroll bars, so the icons can be dragged
  // anywhere in it.
  icons_.SetBounds(workspace_.GetContentArea());
}

void MdiArea::PlaceNew(Frame &frame) {
  const Size area = GetOpenArea();
  const int offset = placed_count_++ % 5 * kCascadeStep;
  Place(frame, offset, offset, area.width * 3 / 4, area.height * 3 / 4);
}

Size MdiArea::GetOpenArea() const {
  const Size area = workspace_.GetSize();
  return Controls::MakeSize(area.width,
                            area.height - icons_.GetUsedSize().height);
}

void MdiArea::Cascade() {
  const auto open = GetOpen();
  const Size area = GetOpenArea();
  // Start over at the top-left before the windows leave the area.
  const int steps = std::max(1, area.height / 4 / kCascadeStep + 1);
  for (std::size_t i = 0; i < open.size(); ++i) {
    const int offset = static_cast<int>(i) % steps * kCascadeStep;
    Place(*open[i], offset, offset, area.width * 3 / 4, area.height * 3 / 4);
  }
}

void MdiArea::Tile() {
  const auto open = GetOpen();
  const int count = static_cast<int>(open.size());
  if (count == 0) {
    return;
  }
  // Columns as even as can be; the last ones take one more if it doesn't
  // come out even.
  int columns = 1;
  while ((columns + 1) * (columns + 1) <= count) {
    ++columns;
  }
  const Size area = GetOpenArea();
  int next = count; // the active (topmost) window goes first
  for (int column = 0; column < columns; ++column) {
    const int left = area.width * column / columns;
    const int right = area.width * (column + 1) / columns;
    const int rows =
        count / columns + (column >= columns - count % columns ? 1 : 0);
    for (int row = 0; row < rows; ++row) {
      const int top = area.height * row / rows;
      const int bottom = area.height * (row + 1) / rows;
      Place(*open[static_cast<std::size_t>(--next)], left, top, right - left,
            bottom - top);
    }
  }
}

} // namespace NC::Winland::App
