#ifndef WINLAND_DRAW_CONTROLS_TEXT_WORDS_H_
#define WINLAND_DRAW_CONTROLS_TEXT_WORDS_H_

#include <cstddef>
#include <string_view>

// Moving through UTF-8 text a word at a time. Offsets are in bytes.
namespace NC::Winland::Draw::Controls {

// Where Ctrl+Right goes: past the rest of this word, then the spaces after.
std::size_t NextWord(std::string_view s, std::size_t offset);
// Where Ctrl+Left goes: back over spaces, then to the start of the word.
std::size_t PrevWord(std::string_view s, std::size_t offset);

struct WordRange {
  std::size_t start, end;
};
// The word, or run of spaces or punctuation, that the character at `offset`
// is in; that of the last character if `offset` is past it.
WordRange FindWordAt(std::string_view s, std::size_t offset);

} // namespace NC::Winland::Draw::Controls

#endif
