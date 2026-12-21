#ifndef WINLAND_DESKTOP_APP_ICONS_H_
#define WINLAND_DESKTOP_APP_ICONS_H_

#include "draw/buffer.h"

#include <memory>
#include <string>
#include <unordered_map>

namespace NC::Winland::Desktop {

// Which icon stands for which application. Applications are told apart by
// their Wayland app_id (what X11 calls the window class).
class AppIcons {
public:
  using Icon = std::shared_ptr<const Draw::Buffer>;

  // `fallback` is for applications without an icon of their own.
  explicit AppIcons(Icon fallback);

  // Gives an application its icon. Null (e.g. it failed to load) leaves it
  // with the fallback.
  void Set(std::string app_id, Icon icon);
  const Icon &Get(const std::string &app_id) const;

private:
  Icon fallback_;
  std::unordered_map<std::string, Icon> icons_;
};

} // namespace NC::Winland::Desktop

#endif
