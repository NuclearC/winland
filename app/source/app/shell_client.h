#ifndef WINLAND_APP_SHELL_CLIENT_H_
#define WINLAND_APP_SHELL_CLIENT_H_

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct winland_shell_v1;
struct winland_window_v1;

namespace NC::Winland::App {

// An item for a window's system menu. Without a label, a separator.
struct SystemMenuItem {
  std::string label; // `&` marks the mnemonic
  std::function<void()> on_click;
};

// What winland should know about a window's menus, as long as this exists.
// Items chosen come as kSystemMenuEvent, with their index as the code.
//
// Must be gone before the window.
class ShellWindow {
public:
  ShellWindow(winland_window_v1 *handle, SDL_WindowID window);
  ShellWindow(const ShellWindow &) = delete; // the connection points to us
  ShellWindow &operator=(const ShellWindow &) = delete;
  ~ShellWindow();

  // `has_menu_bar`: the window has one, so Alt is for that.
  void SetMenus(bool has_menu_bar, const std::vector<SystemMenuItem> &items);

private:
  static void OnMenuItem(void *data, winland_window_v1 *handle,
                         std::uint32_t id);

  winland_window_v1 *handle_;
  SDL_WindowID window_;
};

// Talks to winland about what other compositors don't have
// (protocol/winland-shell-v1.xml). Under those, nothing here does anything.
//
// Must be gone before SDL_Quit, which closes the connection.
class ShellClient {
public:
  ShellClient() = default;
  ShellClient(const ShellClient &) = delete;
  ShellClient &operator=(const ShellClient &) = delete;
  ~ShellClient();

  // Call once, after SDL_Init.
  void Connect();

  // Null without winland. One per window.
  std::unique_ptr<ShellWindow> AddWindow(SDL_Window *window);

  // Ends the session, and us with it. Doesn't ask.
  void LogOff();

private:
  winland_shell_v1 *shell_ = nullptr; // null without winland
};

} // namespace NC::Winland::App

#endif
