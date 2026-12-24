#include "window_manager.h"

#include "backend/backend.h"
#include "desktop/client_window.h"
#include "draw/controls/frame.h"
#include "draw/controls/icon_view.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>

namespace NC::Winland::Desktop {

using Draw::Controls::Control;
using Draw::Controls::Frame;
using Draw::Controls::Input;
using Draw::Controls::InputType;
using Draw::Controls::Point;

namespace {

constexpr int kCascadeStep = 24;
constexpr int kCascadeSteps = 10;

std::uint32_t GetPointerTime(const Input &input) {
  switch (input.type) {
  case InputType::kMotion:
    return input.args.motion.time_msec;
  case InputType::kButton:
    return input.args.button.time_msec;
  case InputType::kScroll:
    return input.args.scroll.time_msec;
  case InputType::kKey:
    break;
  }
  return 0;
}

} // namespace

WindowManager::WindowManager(Backend::Backend &backend, Control &root,
                             Draw::Controls::InputTracker &input,
                             Draw::Controls::IconView &icons,
                             AppIcons app_icons,
                             std::shared_ptr<Draw::Text::Font> font)
    : backend_(backend), root_(root), input_(input), icons_(icons),
      app_icons_(std::move(app_icons)), font_(std::move(font)) {
  // Moving icons is working with the desktop, not with a window.
  icons_.SetOnDragStart(
      std::bind_front(&WindowManager::DeactivateFrames, this));
}

WindowManager::~WindowManager() = default;

void WindowManager::AddToplevel(
    std::unique_ptr<Backend::Shell::Toplevel> toplevel) {
  auto scene_window = backend_.CreateWindow();
  if (!scene_window) {
    return; // backend shutting down; the client gets no window
  }
  windows_.push_back(std::make_unique<ClientWindow>(
      *this, std::move(toplevel), std::move(scene_window), font_));
}

bool WindowManager::DispatchPointer(const Input &input) {
  const bool was_on_client = std::exchange(pointer_on_client_, false);
  // These aren't in the control tree. The backend passes them the button or
  // the wheel by itself, as to other clients.
  if (backend_.PointerMotionOnX11Popup(GetPointerTime(input), input.cursor.x,
                                       input.cursor.y)) {
    pointer_on_client_ = true;
    UpdatePointerShape(input.cursor, was_on_client);
    return true;
  }
  const bool handled = root_.DispatchInput(input);
  // The pointer is over (or captured by) one of our own controls: no
  // client may keep thinking it has it. Not only on motion, as a window may
  // have come in front of the client, or be modal to it, since the last.
  if ((input.type == InputType::kMotion || input.type == InputType::kScroll ||
       input.IsPress()) &&
      !pointer_on_client_) {
    backend_.ClearPointerFocus();
  }
  UpdatePointerShape(input.cursor, was_on_client);
  return handled;
}

void WindowManager::UpdatePointerShape(Point cursor, bool was_on_client) {
  if (!pointer_on_client_) {
    backend_.SetPointerShape(root_.GetPointerShapeAt(cursor));
  } else if (!was_on_client) {
    backend_.SetPointerShape(Draw::PointerShape::kArrow);
  }
}

void WindowManager::Update() {
  const auto removed =
      std::erase_if(windows_, std::mem_fn(&ClientWindow::IsClosed));
  if (removed > 0) {
    ActivateSomeFrame();
  }
}

// ---- Minimizing ------------------------------------------------------------

void WindowManager::Minimize(Frame &frame) {
  if (!frame.IsVisible()) {
    return;
  }
  const auto index = icons_.AddItem(
      frame.GetText(), GetIconFor(frame),
      std::bind_front(&WindowManager::Unminimize, this, std::ref(frame)));
  icons_.SetKey(index, &frame);
  icons_.SetOnMenu(index, std::bind_front(&WindowManager::OpenIconMenu, this,
                                          std::ref(frame)));

  frame.SetVisible(false);
  frame.SetActive(false); // a client loses the keyboard with this
  ActivateSomeFrame();
}

const AppIcons::Icon &WindowManager::GetIconFor(const Frame &frame) const {
  for (const auto &window : windows_) {
    if (&window->GetFrame() == &frame) {
      return window->GetIcon()
                 ? window->GetIcon()
                 : app_icons_.Get(window->GetToplevel().GetAppId());
    }
  }
  return app_icons_.Get(""); // one of our own frames
}

void WindowManager::Unminimize(Frame &frame) {
  if (!icons_.FindKey(&frame)) {
    return;
  }
  RemoveIcon(frame);
  frame.SetVisible(true);
  frame.Activate();
}

void WindowManager::OpenIconMenu(Frame &frame, Point cursor) {
  frame.OpenIconMenu(cursor, std::bind_front(&WindowManager::Unminimize, this,
                                             std::ref(frame)));
}

void WindowManager::RemoveIcon(Frame &frame) {
  frame.GetSystemMenu().Close(); // it may be open for the icon
  if (const auto index = icons_.FindKey(&frame)) {
    icons_.RemoveItem(*index);
  }
}

void WindowManager::Hide(Frame &frame) {
  RemoveIcon(frame);
  const bool was_active = frame.IsActive();
  frame.SetVisible(false);
  frame.SetActive(false);
  if (was_active) {
    ActivateSomeFrame();
  }
}

void WindowManager::UpdateIconLabel(Frame &frame) {
  if (const auto index = icons_.FindKey(&frame)) {
    icons_.SetLabel(*index, frame.GetText());
  }
}

void WindowManager::UpdateIcon(Frame &frame) {
  if (const auto index = icons_.FindKey(&frame)) {
    icons_.SetIcon(*index, GetIconFor(frame));
  }
}

Frame *WindowManager::FindFrame(const WlrToplevel *toplevel) const {
  for (const auto &window : windows_) {
    if (toplevel && window->GetToplevel().GetHandle() == toplevel) {
      return &window->GetFrame();
    }
  }
  return nullptr;
}

Point WindowManager::NextWindowPosition() {
  const int offset = 20 + kCascadeStep * cascade_;
  cascade_ = (cascade_ + 1) % kCascadeSteps;
  return {static_cast<int16_t>(offset), static_cast<int16_t>(offset)};
}

std::vector<Frame *> WindowManager::GetFrames() const {
  std::vector<Frame *> frames, minimized;
  const auto &children = root_.GetChildren();
  for (auto it = children.rbegin(); it != children.rend(); ++it) {
    auto *frame = dynamic_cast<Frame *>(*it);
    if (!frame || frame->IsBlocked()) {
      continue;
    }
    if (frame->IsVisible()) {
      frames.push_back(frame);
    } else if (icons_.FindKey(frame)) {
      minimized.push_back(frame);
    }
  }
  frames.insert(frames.end(), minimized.begin(), minimized.end());
  return frames;
}

void WindowManager::Show(Frame &frame) {
  if (frame.IsVisible()) {
    frame.Activate();
  } else {
    Unminimize(frame);
  }
}

void WindowManager::DeactivateFrames() {
  for (Control *child : root_.GetChildren()) {
    if (auto *frame = dynamic_cast<Frame *>(child)) {
      frame->SetActive(false);
    }
  }
}

void WindowManager::ActivateSomeFrame() {
  Frame *topmost = nullptr;
  // Children are in stacking order, the topmost last.
  for (Control *child : root_.GetChildren()) {
    auto *frame = dynamic_cast<Frame *>(child);
    if (!frame) {
      continue;
    }
    if (!frame->IsVisible()) {
      continue;
    }
    if (frame->IsActive()) {
      return;
    }
    topmost = frame;
  }
  if (topmost) {
    topmost->Activate();
  }
}

} // namespace NC::Winland::Desktop
