#ifndef WINLAND_APP_THEME_CLIENT_H_
#define WINLAND_APP_THEME_CLIENT_H_

#include "draw/theme.h"

#include <cstdint>

struct winland_theme_v1;

namespace NC::Winland::App {

// Keeps our theme (Draw::Theme::Get) the same as winland's, which sends it over
// the Wayland connection (protocol/winland-theme-v1.xml). Under another
// compositor, the theme stays as it is.
//
// Must be gone before SDL_Quit, which closes the connection.
class ThemeClient {
public:
  ThemeClient() = default;
  ThemeClient(const ThemeClient &) = delete; // the connection points to us
  ThemeClient &operator=(const ThemeClient &) = delete;
  ~ThemeClient();

  // Gets the theme. Later changes come by themselves, with a
  // kThemeChangedEvent for each. Call once, after SDL_Init.
  void Connect();

private:
  static void OnColor(void *data, winland_theme_v1 *theme, const char *name,
                      std::uint32_t rgb);
  static void OnFont(void *data, winland_theme_v1 *theme, const char *name,
                     const char *path);
  static void OnOption(void *data, winland_theme_v1 *theme, const char *name,
                       std::uint32_t enabled);
  static void OnDone(void *data, winland_theme_v1 *theme);

  winland_theme_v1 *theme_ = nullptr; // null without winland
  // What has come so far, until all has.
  Draw::Theme pending_;
};

} // namespace NC::Winland::App

#endif
