#include "theme_fonts.h"

#include "draw/controls/text/font_control.h"
#include "draw/theme.h"

#include <cstdio>
#include <print>
#include <utility>

namespace NC::Winland::Draw::Controls {

bool ThemeFonts::Update() {
  const Theme &theme = Theme::Get();
  const Theme defaults;
  const bool has_normal = UpdateSlot(normal_, theme.font, defaults.font);
  const auto old_light = light_.font;
  const bool has_light =
      UpdateSlot(light_, theme.light_font, defaults.light_font);
  if (light_.font && light_.font != old_light) {
    auto bold = light_.font->MakeBold(1, 0);
    if (!bold) {
      bold = light_.font; // better than none
    }
    const auto old = std::exchange(light_bold_, std::move(bold));
    if (old) {
      FontControl::ReplaceFont(old, light_bold_);
    }
  }
  return has_normal && has_light;
}

bool ThemeFonts::UpdateSlot(Slot &slot, const std::string &path,
                            const std::string &fallback) {
  if (slot.font && slot.path == path) {
    return true;
  }
  auto font = Text::Font::Load(path, 0); // 0: the size the file has
  if (!font) {
    std::println(stderr, "can't load the theme's font {}", path);
    if (slot.font || path == fallback) {
      return slot.font != nullptr;
    }
    return UpdateSlot(slot, fallback, fallback);
  }
  const auto old = std::exchange(slot.font, std::move(font));
  slot.path = path;
  if (old) {
    FontControl::ReplaceFont(old, slot.font);
  }
  return true;
}

} // namespace NC::Winland::Draw::Controls
