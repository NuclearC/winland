#include "app/icons.h"

#include "draw/png_image.h"
#include "util/resources.h"

#include <SDL3/SDL.h>

#include <unordered_map>

namespace NC::Winland::App {

std::shared_ptr<const Draw::Buffer> GetIcon(const std::string &name) {
  static std::unordered_map<std::string, std::shared_ptr<const Draw::Buffer>>
      loaded;
  const auto [it, is_new] = loaded.try_emplace(name);
  if (is_new) {
    it->second =
        Draw::LoadPng(Util::GetResourcePath("./resources/icons/" + name));
    if (!it->second) {
      SDL_Log("failed to load icon %s", name.c_str());
    }
  }
  return it->second;
}

} // namespace NC::Winland::App
