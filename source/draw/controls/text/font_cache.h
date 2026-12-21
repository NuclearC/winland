#ifndef WINLAND_DRAW_CONTROLS_TEXT_FONT_CACHE_H_
#define WINLAND_DRAW_CONTROLS_TEXT_FONT_CACHE_H_

#include "draw/text/font.h"

#include <memory>
#include <utility>

namespace NC::Winland::Draw::Controls {

// Keeps something made with a font, e.g. rendered text, until the font or
// what else it was made from changes. See TextCache and WrappedTextCache.
template <typename T> class FontCache {
public:
  // Call when anything but the font changed. That is noticed by itself.
  void Invalidate() { stale_ = true; }

  // What `make` returned for this font, calling it only if needed.
  template <typename Make>
  const T &Get(const std::shared_ptr<Text::Font> &font, Make &&make) {
    if (stale_ || font != font_) {
      value_ = std::forward<Make>(make)();
      font_ = font;
      stale_ = false;
    }
    return value_;
  }

private:
  T value_{};
  // What value_ was made with. Held, so a new font can't be mistaken for it
  // by having its address.
  std::shared_ptr<Text::Font> font_;
  bool stale_ = true;
};

} // namespace NC::Winland::Draw::Controls

#endif
