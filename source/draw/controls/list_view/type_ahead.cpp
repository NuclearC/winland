#include "type_ahead.h"

#include "draw/controls/text/utf8.h"

namespace NC::Winland::Draw::Controls {
namespace {

// Typing goes on with the same text for this long after the last key.
constexpr std::uint32_t kTypingPause = 1000; // msec

} // namespace

TypeAhead::Search TypeAhead::Type(char32_t c, std::uint32_t time_msec) {
  // Unsigned, so it also works when the time wraps around.
  if (time_msec - last_time_ > kTypingPause) {
    typed_.clear();
  }
  last_time_ = time_msec;
  if (typed_.empty() && c == U' ') {
    return {.prefix = {}, .from_next = false};
  }

  // The same letter again: on to the next one, rather than "aa".
  const std::string typed = EncodeUtf8(c);
  const bool again = typed_ == typed;
  if (!again) {
    typed_ += typed;
  }
  // A new search leaves the current item; a longer text may still fit it.
  return {.prefix = typed_, .from_next = again || typed_ == typed};
}

} // namespace NC::Winland::Draw::Controls
