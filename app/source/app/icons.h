#ifndef WINLAND_APP_ICONS_H_
#define WINLAND_APP_ICONS_H_

#include "draw/buffer.h"

#include <memory>
#include <string>

namespace NC::Winland::App {

// The icon in the file `name` of resources/icons, loaded the first time it
// is asked for. Null if it can't be loaded.
std::shared_ptr<const Draw::Buffer> GetIcon(const std::string &name);

} // namespace NC::Winland::App

#endif
