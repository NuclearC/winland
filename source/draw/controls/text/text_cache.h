#ifndef WINLAND_DRAW_CONTROLS_TEXT_TEXT_CACHE_H_
#define WINLAND_DRAW_CONTROLS_TEXT_TEXT_CACHE_H_

#include "draw/controls/text/font_cache.h"
#include "draw/text/font.h"

#include <memory>
#include <string_view>

namespace NC::Winland::Draw::Controls {

// Keeps a rendered line of text, so it is only rendered again after the text
// or the font changes.
class TextCache {
public:
  // Call when the text changed. A change of font is noticed by itself.
  void Invalidate() { rendered_.Invalidate(); }

  // `text` rendered with `font`. Null if there is nothing to draw (no font,
  // or empty text).
  const Text::RenderedText *Get(const std::shared_ptr<Text::Font> &font,
                                std::string_view text);

private:
  FontCache<Text::RenderedText> rendered_;
};

} // namespace NC::Winland::Draw::Controls

#endif
