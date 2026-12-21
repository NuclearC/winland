#include "welcome_window.h"

#include "desktop/window_manager.h"

#include <functional>
#include <print>
#include <utility>

namespace NC::Winland::Desktop {

using Draw::Controls::FrameFlag;

WelcomeWindow::WelcomeWindow(Draw::Controls::Control &root,
                             WindowManager &windows,
                             std::unique_ptr<Draw::Surface> surface,
                             std::shared_ptr<Draw::Text::Font> font,
                             std::shared_ptr<Draw::Text::Font> control_font)
    : windows_(windows),
      frame_(FrameFlag::kMovable | FrameFlag::kMenu | FrameFlag::kMinimizeBox) {
  frame_.SetParent(&root);
  frame_.SetBounds({100, 100}, {260, 110});
  frame_.SetPosition(root.GetCentered(&frame_));
  frame_.SetFont(font);
  frame_.SetText("Hello");
  frame_.SetOnMinimize(std::bind_front(&WelcomeWindow::OnMinimize, this));
  frame_.SetOnClose(std::bind_front(&WelcomeWindow::OnClose, this));
  // Top-level: the frame draws into a scene buffer of its own, so moving
  // or raising it doesn't redraw anything.
  frame_.SetSurface(std::move(surface));

  button_.SetParent(&frame_);
  button_.SetFont(control_font);
  button_.SetText("OK");
  button_.SetBounds({260 - 85, 110 - 35}, {75, 25});
  button_.SetOnClick(std::bind_front(&WelcomeWindow::OnOkClicked, this));

  label_.SetParent(&frame_);
  label_.SetFont(std::move(control_font));
  label_.SetText("Welcome to (vibecoded) Winland!");
  Layout();

  button_.Focus();
  frame_.Activate();
}

void WelcomeWindow::Layout() {
  label_.SizeToText();
  label_.SetPosition(frame_.GetCentered(&label_));
}

void WelcomeWindow::OnMinimize() { windows_.Minimize(frame_); }

void WelcomeWindow::OnClose() { windows_.Hide(frame_); }

// (The press on it already activated the window.)
void WelcomeWindow::OnOkClicked() {
  std::println("clicked OK");
  frame_.RequestClose();
}

} // namespace NC::Winland::Desktop
