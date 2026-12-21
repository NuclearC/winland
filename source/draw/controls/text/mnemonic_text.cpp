#include "mnemonic_text.h"

#include "draw/controls/text/ascii.h"
#include "draw/controls/text/utf8.h"

#include <algorithm>
#include <utility>

namespace NC::Winland::Draw::Controls {
namespace {

constexpr char kMarker = '&';

} // namespace

void MnemonicText::SetText(std::string text) {
  text_ = std::move(text);
  Parse();
}

void MnemonicText::SetHasMarkers(bool has_markers) {
  has_markers_ = has_markers;
  Parse();
}

void MnemonicText::Parse() {
  offset_ = 0;
  length_ = 0;
  if (!has_markers_) {
    display_text_ = text_;
    return;
  }

  display_text_.clear();
  display_text_.reserve(text_.size());
  for (std::size_t i = 0; i < text_.size(); ++i) {
    if (text_[i] != kMarker) {
      display_text_ += text_[i];
      continue;
    }
    if (++i >= text_.size()) {
      break; // a lone trailing marker shows nothing
    }
    if (text_[i] == kMarker) {
      display_text_ += kMarker;
      continue;
    }
    const std::size_t length =
        std::min(GetSequenceLength(text_[i]), text_.size() - i);
    if (!HasMnemonic()) {
      offset_ = display_text_.size();
      length_ = length;
    }
    display_text_.append(text_, i, length);
    i += length - 1;
  }
}

char MnemonicText::GetMnemonic() const {
  return length_ == 1 ? ToLowerAscii(display_text_[offset_]) : 0;
}

std::string_view MnemonicText::GetTextBeforeMnemonic() const {
  return std::string_view(display_text_).substr(0, offset_);
}

std::string_view MnemonicText::GetMnemonicText() const {
  return std::string_view(display_text_).substr(offset_, length_);
}

} // namespace NC::Winland::Draw::Controls
