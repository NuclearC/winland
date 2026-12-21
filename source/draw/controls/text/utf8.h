#ifndef WINLAND_DRAW_CONTROLS_TEXT_UTF8_H_
#define WINLAND_DRAW_CONTROLS_TEXT_UTF8_H_

#include <cstddef>
#include <string>
#include <string_view>

// Moving through UTF-8 text a character at a time. Offsets are in bytes.
namespace NC::Winland::Draw::Controls {

// Length in bytes of the sequence starting with `first`; 1 if it can't start
// one.
std::size_t GetSequenceLength(char first);

// `offset` moved back to the start of the character it is in.
std::size_t ToCharStart(std::string_view s, std::size_t offset);

// The start of the character after / before the one at `offset`, stopping at
// the ends of the text.
std::size_t NextChar(std::string_view s, std::size_t offset);
std::size_t PrevChar(std::string_view s, std::size_t offset);

std::string EncodeUtf8(char32_t c);

} // namespace NC::Winland::Draw::Controls

#endif
