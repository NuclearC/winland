#include "words.h"

#include "draw/controls/text/utf8.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {
namespace {

// Letters, digits and anything not ASCII make words; the rest is between
// them.
enum class CharClass { kSpace, kWord, kPunctuation };

CharClass ClassAt(std::string_view s, std::size_t offset) {
  const auto c = static_cast<unsigned char>(s[offset]);
  if (c == ' ' || c == '\t') {
    return CharClass::kSpace;
  }
  if (c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
      (c >= 'A' && c <= 'Z') || c == '_') {
    return CharClass::kWord;
  }
  return CharClass::kPunctuation;
}

} // namespace

std::size_t NextWord(std::string_view s, std::size_t offset) {
  if (offset >= s.size()) {
    return s.size();
  }
  const CharClass start = ClassAt(s, offset);
  while (offset < s.size() && start != CharClass::kSpace &&
         ClassAt(s, offset) == start) {
    offset = NextChar(s, offset);
  }
  while (offset < s.size() && ClassAt(s, offset) == CharClass::kSpace) {
    offset = NextChar(s, offset);
  }
  return offset;
}

std::size_t PrevWord(std::string_view s, std::size_t offset) {
  while (offset > 0 &&
         ClassAt(s, PrevChar(s, offset)) == CharClass::kSpace) {
    offset = PrevChar(s, offset);
  }
  if (offset == 0) {
    return 0;
  }
  const CharClass word = ClassAt(s, PrevChar(s, offset));
  while (offset > 0 && ClassAt(s, PrevChar(s, offset)) == word) {
    offset = PrevChar(s, offset);
  }
  return offset;
}

WordRange FindWordAt(std::string_view s, std::size_t offset) {
  if (s.empty()) {
    return {0, 0};
  }
  const std::size_t on = std::min(offset, PrevChar(s, s.size()));
  const CharClass type = ClassAt(s, on);
  std::size_t start = on, end = NextChar(s, on);
  while (start > 0 && ClassAt(s, PrevChar(s, start)) == type) {
    start = PrevChar(s, start);
  }
  while (end < s.size() && ClassAt(s, end) == type) {
    end = NextChar(s, end);
  }
  return {start, end};
}

} // namespace NC::Winland::Draw::Controls
