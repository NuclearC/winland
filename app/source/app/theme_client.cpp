#include "app/theme_client.h"

#include "app/events.h"
#include "app/wayland_binder.h"
#include "winland-theme-v1-client-protocol.h"

#include <SDL3/SDL.h>
#include <wayland-client.h>

#include <utility>

namespace NC::Winland::App {

ThemeClient::~ThemeClient() {
  if (theme_) {
    winland_theme_v1_destroy(theme_);
  }
}

void ThemeClient::Connect() {
  WaylandBinder binder;
  wl_proxy *proxy = binder.Bind(winland_theme_v1_interface, 3);
  if (!proxy) {
    return;
  }
  theme_ = reinterpret_cast<winland_theme_v1 *>(proxy);
  static constexpr winland_theme_v1_listener kListener = {
      .color = &ThemeClient::OnColor,
      .done = &ThemeClient::OnDone,
      .font = &ThemeClient::OnFont,
      .option = &ThemeClient::OnOption,
  };
  winland_theme_v1_add_listener(theme_, &kListener, this);
  binder.Roundtrip(); // the theme
  binder.Release(proxy);
}

void ThemeClient::OnColor(void *data, winland_theme_v1 * /*theme*/,
                          const char *name, std::uint32_t rgb) {
  // Names we don't know are from a newer winland.
  static_cast<ThemeClient *>(data)->pending_.SetColor(
      name, Draw::RGB8(static_cast<std::uint8_t>(rgb >> 16),
                       static_cast<std::uint8_t>(rgb >> 8),
                       static_cast<std::uint8_t>(rgb)));
}

void ThemeClient::OnFont(void *data, winland_theme_v1 * /*theme*/,
                         const char *name, const char *path) {
  static_cast<ThemeClient *>(data)->pending_.SetFont(name, path);
}

void ThemeClient::OnOption(void *data, winland_theme_v1 * /*theme*/,
                           const char *name, std::uint32_t enabled) {
  static_cast<ThemeClient *>(data)->pending_.SetOption(name, enabled != 0);
}

void ThemeClient::OnDone(void *data, winland_theme_v1 * /*theme*/) {
  auto *self = static_cast<ThemeClient *>(data);
  Draw::Theme::Set(std::exchange(self->pending_, Draw::Theme()));
  SDL_Event event{};
  event.type = kThemeChangedEvent;
  SDL_PushEvent(&event);
}

} // namespace NC::Winland::App
