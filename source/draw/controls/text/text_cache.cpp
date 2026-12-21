#include "text_cache.h"

namespace NC::Winland::Draw::Controls {

const Text::RenderedText *
TextCache::Get(const std::shared_ptr<Text::Font> &font, std::string_view text) {
  const Text::RenderedText &rendered = rendered_.Get(font, [&] {
    return font && !text.empty() ? font->Render(text) : Text::RenderedText{};
  });
  return rendered.mask.IsEmpty() ? nullptr : &rendered;
}

} // namespace NC::Winland::Draw::Controls
