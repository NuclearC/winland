#include "wrapped_text_cache.h"

#include "draw/controls/text/text_wrap.h"

#include <string>

namespace NC::Winland::Draw::Controls {

const std::vector<Text::RenderedText> &
WrappedTextCache::Get(const std::shared_ptr<Text::Font> &font,
                      std::string_view text) {
  return lines_.Get(font, [&] {
    std::vector<Text::RenderedText> lines;
    if (font) {
      for (const std::string &line :
           WrapText(*font, text, max_width_, max_lines_)) {
        lines.push_back(font->Render(line));
      }
    }
    return lines;
  });
}

} // namespace NC::Winland::Draw::Controls
