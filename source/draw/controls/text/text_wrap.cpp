#include "text_wrap.h"

#include "draw/controls/text/utf8.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {
namespace {

// Length in bytes of the longest start of `text` that is at most `width`
// pixels wide. Never splits a UTF-8 sequence.
std::size_t FittingPrefix(const Text::Font &font, std::string_view text,
                          int width) {
  std::size_t fits = 0;
  while (fits < text.size()) {
    const std::size_t next = NextChar(text, fits);
    if (font.MeasureWidth(text.substr(0, next)) > width) {
      break;
    }
    fits = next;
  }
  return fits;
}

std::string_view TrimLeft(std::string_view s) {
  s.remove_prefix(std::min(s.find_first_not_of(' '), s.size()));
  return s;
}

std::string_view TrimRight(std::string_view s) {
  return s.substr(0, s.find_last_not_of(' ') + 1); // npos + 1 is 0
}

} // namespace

std::vector<std::string> WrapText(const Text::Font &font, std::string_view text,
                                  int max_width, std::size_t max_lines) {
  std::vector<std::string> lines;
  std::string_view rest = TrimRight(TrimLeft(text));

  while (!rest.empty()) {
    const std::size_t fits = FittingPrefix(font, rest, max_width);
    if (fits == rest.size()) {
      lines.emplace_back(rest);
      break;
    }
    if (lines.size() + 1 == max_lines) {
      constexpr std::string_view kEllipsis = "...";
      const int width = max_width - font.MeasureWidth(kEllipsis);
      std::string line(
          TrimRight(rest.substr(0, FittingPrefix(font, rest, width))));
      lines.push_back(line.append(kEllipsis));
      break;
    }
    // The last space that has only fitting text before it. `rest` starts
    // with a non-space, so there is always something before it.
    std::size_t end = rest.rfind(' ', fits);
    if (end == std::string_view::npos) {
      end = std::max(fits, NextChar(rest, 0)); // always get further
    }
    lines.emplace_back(TrimRight(rest.substr(0, end)));
    rest = TrimLeft(rest.substr(end));
  }
  return lines;
}

} // namespace NC::Winland::Draw::Controls
