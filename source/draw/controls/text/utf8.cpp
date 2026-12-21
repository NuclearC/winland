#include "utf8.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {
namespace {

// Not the first byte of its character.
bool IsContinuation(char c) {
  return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
}

} // namespace

std::size_t GetSequenceLength(char first) {
  const auto lead = static_cast<unsigned char>(first);
  if ((lead & 0xe0) == 0xc0) {
    return 2;
  }
  if ((lead & 0xf0) == 0xe0) {
    return 3;
  }
  if ((lead & 0xf8) == 0xf0) {
    return 4;
  }
  return 1;
}

std::size_t ToCharStart(std::string_view s, std::size_t offset) {
  offset = std::min(offset, s.size());
  while (offset > 0 && offset < s.size() && IsContinuation(s[offset])) {
    --offset;
  }
  return offset;
}

std::size_t NextChar(std::string_view s, std::size_t offset) {
  if (offset >= s.size()) {
    return s.size();
  }
  ++offset;
  while (offset < s.size() && IsContinuation(s[offset])) {
    ++offset;
  }
  return offset;
}

std::size_t PrevChar(std::string_view s, std::size_t offset) {
  if (offset == 0) {
    return 0;
  }
  --offset;
  while (offset > 0 && IsContinuation(s[offset])) {
    --offset;
  }
  return offset;
}

std::string EncodeUtf8(char32_t c) {
  std::string out;
  if (c < 0x80) {
    out += static_cast<char>(c);
  } else if (c < 0x800) {
    out += static_cast<char>(0xc0 | (c >> 6));
    out += static_cast<char>(0x80 | (c & 0x3f));
  } else if (c < 0x10000) {
    out += static_cast<char>(0xe0 | (c >> 12));
    out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
    out += static_cast<char>(0x80 | (c & 0x3f));
  } else {
    out += static_cast<char>(0xf0 | (c >> 18));
    out += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
    out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
    out += static_cast<char>(0x80 | (c & 0x3f));
  }
  return out;
}

} // namespace NC::Winland::Draw::Controls
