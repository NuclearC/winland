#ifndef WINLAND_DRAW_CONTROLS_TEXT_THEME_FONTS_H_
#define WINLAND_DRAW_CONTROLS_TEXT_THEME_FONTS_H_

#include "draw/text/font.h"

#include <memory>
#include <string>

namespace NC::Winland::Draw::Controls {

// The theme's fonts, loaded. Give them to the controls, and call Update when
// the theme has changed.
class ThemeFonts {
public:
  // Loads the fonts the theme names now, if they are others than before, and
  // gives them to every control that has the old ones. Whatever was laid out
  // around those by hand needs that done again.
  //
  // A font that can't be loaded is reported on stderr, and the one before
  // stays, or at first the default theme's. False if there isn't even that.
  bool Update();

  // For window titles, menu bars and menus.
  const std::shared_ptr<Text::Font> &GetNormal() const { return normal_.font; }
  // For the items of list and icon views.
  const std::shared_ptr<Text::Font> &GetLight() const { return light_.font; }
  // The light one made bold: for the other controls inside windows, e.g.
  // labels, buttons and edit boxes.
  const std::shared_ptr<Text::Font> &GetLightBold() const {
    return light_bold_;
  }

private:
  struct Slot {
    std::shared_ptr<Text::Font> font;
    std::string path; // what it was loaded from
  };
  static bool UpdateSlot(Slot &slot, const std::string &path,
                         const std::string &fallback);

  // Never the same object, even for the same file: they may part later.
  Slot normal_, light_;
  std::shared_ptr<Text::Font> light_bold_; // made from light_

};

} // namespace NC::Winland::Draw::Controls

#endif
