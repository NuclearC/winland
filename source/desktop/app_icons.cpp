#include "app_icons.h"

#include <utility>

namespace NC::Winland::Desktop {

AppIcons::AppIcons(Icon fallback) : fallback_(std::move(fallback)) {}

void AppIcons::Set(std::string app_id, Icon icon) {
  if (icon) {
    icons_.insert_or_assign(std::move(app_id), std::move(icon));
  }
}

const AppIcons::Icon &AppIcons::Get(const std::string &app_id) const {
  const auto it = icons_.find(app_id);
  return it != icons_.end() ? it->second : fallback_;
}

} // namespace NC::Winland::Desktop
