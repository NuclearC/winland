#ifndef WINLAND_DRAW_CONTROLS_TEXT_WRAPPED_TEXT_CACHE_H_
#define WINLAND_DRAW_CONTROLS_TEXT_WRAPPED_TEXT_CACHE_H_

#include "draw/controls/text/font_cache.h"
#include "draw/text/font.h"

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

namespace NC::Winland::Draw::Controls {

// Keeps a text wrapped (see WrapText) and rendered, so that is only done
// again after the text or the font changes.
class WrappedTextCache {
public:
  // The limits are WrapText's.
  WrappedTextCache(int max_width, std::size_t max_lines)
      : max_width_(max_width), max_lines_(max_lines) {}

  // Call when the text changed. A change of font is noticed by itself.
  void Invalidate() { lines_.Invalidate(); }

  // The lines of `text`, top to bottom. None without a font.
  const std::vector<Text::RenderedText> &
  Get(const std::shared_ptr<Text::Font> &font, std::string_view text);

private:
  int max_width_;
  std::size_t max_lines_;

  FontCache<std::vector<Text::RenderedText>> lines_;
};

} // namespace NC::Winland::Draw::Controls

#endif
