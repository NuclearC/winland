#include "app/application.h"

#include "app/events.h"
#include "app/timer.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <utility>

namespace NC::Winland::App {

namespace Controls = Draw::Controls;

Application::~Application() {
  // The last first: SDL destroys a window's children along with it.
  while (!windows_.empty()) {
    windows_.pop_back();
  }
}

bool Application::Init(const std::string &name, const std::string &id) {
  SDL_SetAppMetadata(name.c_str(), nullptr, id.c_str()); // before SDL_Init
  // Otherwise closing the main window quits whatever its callback says.
  SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    SDL_Log("SDL_Init failed: %s", SDL_GetError());
    return false;
  }
  sdl_.initialized = true;
  // Ours start at SDL_EVENT_USER: nothing has registered any yet.
  SDL_RegisterEvents(kEventsEnd - kThemeChangedEvent);

  theme_.Connect(); // without winland, the default theme
  shell_.Connect();
  if (!fonts_.Update()) {
    SDL_Log("failed to load the fonts");
    return false;
  }
  return true;
}

// ---- Windows ---------------------------------------------------------------

Window *Application::OpenMainWindow(const std::string &title,
                                    Controls::Size size) {
  auto window = std::make_unique<Window>(pointer_, shell_);
  if (!window->Create(title, size)) {
    return nullptr;
  }
  window->SetIcon(icon_);
  window->SetOnCloseRequested(std::bind_front(&Application::Quit, this));
  windows_.push_back({.window = std::move(window)});
  return windows_.back().window.get();
}

bool Application::OpenDialogWindow(Controls::Dialog &dialog) {
  if (windows_.empty() ||
      std::ranges::contains(windows_, &dialog, &OpenWindow::dialog)) {
    return false;
  }
  // In front of the last one that stays: this may be called by a dialog that is
  // closing.
  Window *owner = windows_.front().window.get();
  for (const OpenWindow &open : windows_) {
    if (!open.window->IsClosed()) {
      owner = open.window.get();
    }
  }
  auto window = std::make_unique<Window>(pointer_, shell_);
  if (!window->CreateDialog(dialog.GetText(), dialog.GetClientSize(), *owner)) {
    return false;
  }
  window->SetIcon(icon_);
  window->SetRoot(dialog);
  window->SetOnCloseRequested(
      std::bind_front(&Controls::Dialog::Close, &dialog));
  dialog.SetOnClose(std::bind_front(&Window::Close, window.get()));
  windows_.push_back(
      {.window = std::move(window), .owner = owner, .dialog = &dialog});
  return true;
}

void Application::OpenDialog(Controls::Dialog &dialog) {
  if (OpenDialogWindow(dialog)) {
    dialog.NotifyOpened();
  }
}

void Application::OpenDialog(std::unique_ptr<Controls::Dialog> dialog) {
  Controls::Dialog &opened = *dialog;
  if (OpenDialogWindow(opened)) {
    windows_.back().owned_dialog = std::move(dialog);
    opened.NotifyOpened();
  }
}

void Application::ShowMessage(const std::string &title,
                              const std::vector<std::string> &lines) {
  OpenDialog(std::make_unique<MessageDialog>(title, lines, GetControlFont(),
                                             MessageDialog::Buttons::kOk));
}

void Application::Confirm(const std::string &title,
                          const std::vector<std::string> &lines,
                          std::function<void()> on_ok) {
  OpenDialog(std::make_unique<MessageDialog>(title, lines, GetControlFont(),
                                             MessageDialog::Buttons::kOkCancel,
                                             std::move(on_ok)));
}

void Application::RemoveClosed() {
  // Those in front of a closed one go along with it. Owners come first.
  for (const OpenWindow &open : windows_) {
    if (open.owner && open.owner->IsClosed()) {
      open.window->Close();
    }
  }
  // The last first: SDL destroys a window's children along with it.
  for (std::size_t i = windows_.size(); i-- > 1;) {
    if (windows_[i].window->IsClosed()) {
      windows_[i].dialog->SetOnClose(nullptr);
      windows_.erase(windows_.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
}

void Application::RunLater() {
  // They may add others, which then run the next time.
  for (const auto &callback : std::exchange(later_, {})) {
    callback();
  }
}

// ---- Events ----------------------------------------------------------------

void Application::Run(Controls::Control &root) {
  if (windows_.empty()) {
    return;
  }
  windows_.front().window->SetRoot(root);
  running_ = true;

  while (running_) {
    for (const OpenWindow &open : windows_) {
      open.window->Update();
    }

    SDL_Event event;
    // Everything that is waiting before drawing again, so fast pointer
    // motion doesn't fall behind.
    bool has_event = SDL_WaitEvent(&event);
    while (has_event) {
      HandleEvent(event);
      RemoveClosed();
      RunLater();
      has_event = running_ && SDL_PollEvent(&event);
    }
  }
}

void Application::OnThemeChanged() {
  fonts_.Update();
  if (on_theme_changed_) {
    on_theme_changed_();
  }
  for (const OpenWindow &open : windows_) {
    if (open.dialog) { // its size depends on the font
      open.window->Resize(open.dialog->GetClientSize());
    }
    open.window->RedrawAll();
  }
}

void Application::HandleEvent(const SDL_Event &event) {
  if (event.type == SDL_EVENT_QUIT) {
    Quit();
    return;
  }
  if (event.type == kThemeChangedEvent) {
    OnThemeChanged();
    return;
  }
  if (event.type == kTimerEvent) {
    Timer::HandleEvent(event);
    return;
  }

  const SDL_Window *target = event.type == kSystemMenuEvent
                                 ? SDL_GetWindowFromID(event.user.windowID)
                                 : SDL_GetWindowFromEvent(&event);
  for (const OpenWindow &open : windows_) {
    if (target && open.window->Owns(target)) {
      // It may open a dialog, which changes windows_: don't go on after it.
      Window &window = *open.window;
      window.HandleEvent(event, &open != &windows_.back());
      return;
    }
  }
}

} // namespace NC::Winland::App
