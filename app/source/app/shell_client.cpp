#include "app/shell_client.h"

#include "app/events.h"
#include "app/wayland_binder.h"
#include "winland-shell-v1-client-protocol.h"

#include <wayland-client.h>

namespace NC::Winland::App {

// ---- ShellWindow -----------------------------------------------------------

ShellWindow::ShellWindow(winland_window_v1 *handle, SDL_WindowID window)
    : handle_(handle), window_(window) {
  static constexpr winland_window_v1_listener kListener = {
      .menu_item = &ShellWindow::OnMenuItem,
  };
  winland_window_v1_add_listener(handle_, &kListener, this);
}

ShellWindow::~ShellWindow() { winland_window_v1_destroy(handle_); }

void ShellWindow::SetMenus(bool has_menu_bar,
                           const std::vector<SystemMenuItem> &items) {
  if (has_menu_bar) {
    winland_window_v1_set_menu_bar(handle_);
  }
  std::uint32_t id = 0;
  for (const SystemMenuItem &item : items) {
    if (item.label.empty()) {
      winland_window_v1_add_menu_separator(handle_);
    } else {
      winland_window_v1_add_menu_item(handle_, id, item.label.c_str(),
                                      item.on_click ? 1 : 0);
    }
    ++id;
  }
  winland_window_v1_apply(handle_);
}

// SDL is in the middle of reading the connection here, which is no time to open
// a window: leave the rest to the event loop.
void ShellWindow::OnMenuItem(void *data, winland_window_v1 * /*handle*/,
                             std::uint32_t id) {
  SDL_Event event{};
  event.type = kSystemMenuEvent;
  event.user.windowID = static_cast<ShellWindow *>(data)->window_;
  event.user.code = static_cast<Sint32>(id);
  SDL_PushEvent(&event);
}

// ---- ShellClient -----------------------------------------------------------

ShellClient::~ShellClient() {
  if (shell_) {
    winland_shell_v1_destroy(shell_);
  }
}

void ShellClient::Connect() {
  WaylandBinder binder;
  if (wl_proxy *proxy = binder.Bind(winland_shell_v1_interface, 1)) {
    binder.Release(proxy);
    shell_ = reinterpret_cast<winland_shell_v1 *>(proxy);
  }
}

std::unique_ptr<ShellWindow> ShellClient::AddWindow(SDL_Window *window) {
  auto *surface = static_cast<wl_surface *>(
      SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                             SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
  if (!shell_ || !surface) {
    return nullptr;
  }
  winland_window_v1 *handle = winland_shell_v1_get_window(shell_, surface);
  return handle ? std::make_unique<ShellWindow>(handle, SDL_GetWindowID(window))
                : nullptr;
}

void ShellClient::LogOff() {
  if (shell_) {
    winland_shell_v1_log_off(shell_);
  }
}

} // namespace NC::Winland::App
