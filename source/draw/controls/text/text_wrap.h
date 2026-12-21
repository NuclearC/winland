#ifndef WINLAND_DRAW_CONTROLS_TEXT_TEXT_WRAP_H_
#define WINLAND_DRAW_CONTROLS_TEXT_TEXT_WRAP_H_

#include "draw/text/font.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace NC::Winland::Draw::Controls {

// Splits `text` into at most `max_lines` lines that fit `max_width` pixels,
// between words where possible, and inside them (long file names) where not.
// Text that is still too long ends in "...". 0 for `max_lines` is no limit.
std::vector<std::string> WrapText(const Text::Font &font, std::string_view text,
                                  int max_width, std::size_t max_lines);

} // namespace NC::Winland::Draw::Controls

#endif
