#include "system_menu.h"

#include "draw/controls/frame.h"

#include <functional>
#include <utility>

namespace NC::Winland::Draw::Controls {

SystemMenu::SystemMenu(Frame &frame) : frame_(frame) {
  restore_ = &AddItem("&Restore", std::bind_front(&SystemMenu::Restore, this));
  move_ = &AddItem("&Move", std::bind_front(&SystemMenu::StartMove, this));
  size_ = &AddItem("&Size", std::bind_front(&SystemMenu::StartResize, this));
  minimize_ =
      &AddItem("Mi&nimize", std::bind_front(&Frame::RequestMinimize, &frame));
  maximize_ =
      &AddItem("Ma&ximize", std::bind_front(&SystemMenu::Maximize, this));
  AddSeparator();
  close_ = &AddItem("&Close", std::bind_front(&Frame::RequestClose, &frame));
}

void SystemMenu::UpdateItems(std::function<void()> unminimize) {
  unminimize_ = std::move(unminimize);
  const bool minimized = IsForIcon();
  restore_->SetEnabled(minimized || frame_.IsMaximized());
  move_->SetEnabled(!minimized && frame_.CanMove());
  size_->SetEnabled(!minimized && frame_.CanResize());
  minimize_->SetEnabled(!minimized && frame_.CanMinimize());
  // Left out of child frames that never can.
  minimize_->SetVisible(!frame_.GetFlags().HasAny(FrameFlag::kChild) ||
                        frame_.GetFlags().HasAny(FrameFlag::kMinimizeBox));
  maximize_->SetEnabled(frame_.CanMaximize());
  close_->SetEnabled(frame_.CanClose());
  // Alt+F4 is for the window around a child.
  close_->SetShortcutText(
      frame_.GetFlags().HasAny(FrameFlag::kChild) ? "Ctrl+F4" : "Alt+F4");
}

void SystemMenu::Restore() {
  if (unminimize_) {
    unminimize_(); // as it was, maximized or not
  } else {
    frame_.Restore();
  }
}

void SystemMenu::Maximize() {
  if (unminimize_) {
    unminimize_();
  }
  frame_.Maximize();
}

void SystemMenu::StartMove() { frame_.BeginMove(GetLastCursor()); }

void SystemMenu::StartResize() {
  constexpr uint8_t kCorner = uint8_t{kEdgeRight} | uint8_t{kEdgeBottom};
  frame_.BeginResize(kCorner, GetLastCursor());
}

} // namespace NC::Winland::Draw::Controls
