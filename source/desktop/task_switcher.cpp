#include "task_switcher.h"

#include "desktop/window_manager.h"
#include "draw/controls/frame.h"
#include "draw/controls/painting.h"
#include "draw/theme.h"

#include <wlr/types/wlr_keyboard.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace NC::Winland::Desktop {

using Draw::Controls::Frame;
using Draw::Controls::MakeRect;

namespace {

// ---- Metrics (pixels) ------------------------------------------------------

constexpr int kWidth = 340;
constexpr int kHeight = 56;
constexpr int kIconSize = 32;
constexpr int kPadding = 12; // around the icon, and right of the title

bool IsAlt(std::uint32_t keysym) {
  return keysym == XKB_KEY_Alt_L || keysym == XKB_KEY_Alt_R ||
         keysym == XKB_KEY_Meta_L || keysym == XKB_KEY_Meta_R; // with Shift
}

bool IsTab(std::uint32_t keysym) {
  return keysym == XKB_KEY_Tab || keysym == XKB_KEY_ISO_Left_Tab;
}

} // namespace

TaskSwitcher::TaskSwitcher(Control &root, WindowManager &windows,
                           std::shared_ptr<Draw::Text::Font> font)
    : windows_(windows) {
  SetVisible(false);
  SetFont(std::move(font));
  SetSize({kWidth, kHeight});
  SetParent(&root);
}

// ---- Keys ------------------------------------------------------------------

bool TaskSwitcher::HandleKey(const Backend::Event::Payload &args) {
  const auto &key = args.key;
  const bool alt = key.modifiers & WLR_MODIFIER_ALT;
  const bool starts = key.pressed && alt && IsTab(key.keysym) &&
                      !(key.modifiers & WLR_MODIFIER_CTRL) &&
                      !(key.modifiers & WLR_MODIFIER_LOGO);
  if (!switching_ && (!starts || !Start())) {
    return false;
  }

  if (!key.pressed) {
    if (IsAlt(key.keysym)) {
      Finish(cancelled_ ? active_before_ : selected_);
    }
    return true;
  }
  if (!alt) {
    // Its release never came, e.g. after switching to another VT.
    Finish(active_before_);
    return false;
  }
  if (key.keysym == XKB_KEY_Escape) {
    // The window gets the keyboard back once Alt is released, so that it
    // doesn't take that for a press of Alt alone.
    cancelled_ = true;
    SetVisible(false);
  } else if (IsTab(key.keysym) && !cancelled_) {
    Move(key.modifiers & WLR_MODIFIER_SHIFT ? -1 : 1);
  }
  return true;
}

// ---- Switching -------------------------------------------------------------

bool TaskSwitcher::Start() {
  order_ = windows_.GetFrames();
  if (order_.empty()) {
    return false;
  }
  const auto active = std::ranges::find_if(order_, &Frame::IsActive);
  active_before_ = active != order_.end() ? *active : nullptr;
  selected_ = active_before_;
  switching_ = true;
  cancelled_ = false;
  windows_.DeactivateFrames();
  return true;
}

void TaskSwitcher::Move(int direction) {
  const auto frames = windows_.GetFrames();
  std::erase_if(order_, [&](Frame *frame) {
    return !std::ranges::contains(frames, frame);
  });
  if (order_.empty()) {
    selected_ = nullptr;
    SetVisible(false);
    return;
  }

  const int count = static_cast<int>(order_.size());
  const auto it = std::ranges::find(order_, selected_);
  int index = direction > 0 ? 0 : count - 1; // if none is selected
  if (it != order_.end()) {
    index = static_cast<int>(it - order_.begin());
    index = (index + direction + count) % count;
  }
  selected_ = order_[static_cast<std::size_t>(index)];

  icon_ = windows_.GetIconFor(*selected_);
  SetText(selected_->GetText());
  if (!GetSurface()) {
    SetSurface(CreateSurface()); // so it shows above the windows
  }
  SetPosition(GetParent()->GetCentered(this));
  BringToFront();
  SetVisible(true);
  CapturePointer(); // closes an open menu
  RequestRedraw();  // the icon
}

void TaskSwitcher::Finish(Frame *frame) {
  switching_ = false;
  SetVisible(false);
  if (frame && std::ranges::contains(windows_.GetFrames(), frame)) {
    windows_.Show(*frame);
  }
  order_.clear();
  selected_ = active_before_ = nullptr;
}

// ---- Drawing ---------------------------------------------------------------

void TaskSwitcher::Draw(Draw::Canvas &cv) {
  const Draw::Rectangle bounds = GetAbsoluteBounds();
  Draw::Controls::DrawButtonBox(cv, bounds, Draw::Controls::Bevel::kRaised);

  if (icon_) {
    Draw::Controls::DrawCentered(
        cv, *icon_,
        MakeRect(bounds.x + kPadding, bounds.y, kIconSize, bounds.height));
  }
  const int left = 2 * kPadding + kIconSize;
  DrawText(cv, Draw::Theme::Get().text,
           MakeRect(bounds.x + left, bounds.y, bounds.width - left - kPadding,
                    bounds.height),
           Draw::Controls::TextAlign::kLeft);
}

} // namespace NC::Winland::Desktop
