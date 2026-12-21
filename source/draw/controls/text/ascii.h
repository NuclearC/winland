#ifndef WINLAND_DRAW_CONTROLS_TEXT_ASCII_H_
#define WINLAND_DRAW_CONTROLS_TEXT_ASCII_H_

#include <algorithm>
#include <string_view>

// Upper and lower case, for ASCII letters only: other characters only match
// themselves.
namespace NC::Winland::Draw::Controls {

constexpr char ToLowerAscii(char c) {
  return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// Whether `text` starts with `prefix`, in either case.
constexpr bool StartsWithIgnoringCase(std::string_view text,
                                      std::string_view prefix) {
  return text.size() >= prefix.size() &&
         std::ranges::equal(text.substr(0, prefix.size()), prefix, {},
                            ToLowerAscii, ToLowerAscii);
}

} // namespace NC::Winland::Draw::Controls

#endif
