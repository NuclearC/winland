#include "multiline_label.h"

#include "draw/controls/text/text_wrap.h"

#include <cstddef>
#include <string_view>

namespace NC::Winland::Draw::Controls {

void MultilineLabel::SizeToText(int width) {
  if (GetFont()) {
    SetSize(GetPreferredSize(MakeSize(width, 0)));
  }
}

Size MultilineLabel::GetPreferredSize(Size available) const {
  const auto lines = static_cast<int>(GetLines(available.width).size());
  return MakeSize(available.width, lines * GetLineHeight());
}

void MultilineLabel::OnTextChanged() {
  lines_.Invalidate();
  NotifyPreferredSizeChanged();
}

const std::vector<Text::RenderedText> &
MultilineLabel::GetLines(int width) const {
  if (width != lines_width_) {
    lines_width_ = width;
    lines_.Invalidate();
  }
  return lines_.Get(GetFont(), [&] {
    std::vector<Text::RenderedText> lines;
    const auto &font = GetFont();
    std::string_view rest = GetDisplayText();
    if (!font || width <= 0 || rest.empty()) {
      return lines;
    }
    while (true) {
      const std::size_t end = rest.find('\n');
      const auto wrapped = WrapText(*font, rest.substr(0, end), width, 0);
      for (const std::string &line : wrapped) {
        lines.push_back(font->Render(line));
      }
      if (wrapped.empty()) {
        lines.emplace_back(); // an empty line
      }
      if (end == std::string_view::npos) {
        return lines;
      }
      rest.remove_prefix(end + 1);
    }
  });
}

void MultilineLabel::Draw(Canvas &cv) {
  DrawBackground(cv);

  const Rectangle bounds = GetAbsoluteBounds();
  const Rectangle clip = cv.GetClip();
  const int line_height = GetLineHeight();
  int y = bounds.y;
  for (const auto &line : GetLines(bounds.width)) {
    // Compared as ints: far down a long text, lines are out of the range of
    // drawing coordinates.
    if (y >= clip.y + clip.height) {
      break;
    }
    if (y + line_height > clip.y && !line.mask.IsEmpty()) {
      const int spare = bounds.width - line.mask.GetWidth();
      int x = bounds.x;
      if (GetAlign() == TextAlign::kCenter) {
        x += spare / 2;
      } else if (GetAlign() == TextAlign::kRight) {
        x += spare;
      }
      cv.DrawMask(GetTextColor(), line.mask, static_cast<int16_t>(x),
                  static_cast<int16_t>(y));
    }
    y += line_height;
  }
}

} // namespace NC::Winland::Draw::Controls
