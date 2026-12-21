#ifndef WINLAND_DRAW_CONTROLS_TEXT_MNEMONIC_TEXT_H_
#define WINLAND_DRAW_CONTROLS_TEXT_MNEMONIC_TEXT_H_

#include <cstddef>
#include <string>
#include <string_view>

namespace NC::Winland::Draw::Controls {

// A control's text, and the mnemonic marked in it.
//
// With markers on, an `&` marks the next character as the mnemonic: "&File"
// shows "File" with the F underlined. "&&" shows a single "&". Only the first
// marker counts. With markers off (the default) the text shows as it is.
class MnemonicText {
public:
  // As set, with the markers.
  const std::string &GetText() const { return text_; }
  void SetText(std::string text);

  bool HasMarkers() const { return has_markers_; }
  void SetHasMarkers(bool has_markers);

  // As shown, without the markers.
  const std::string &GetDisplayText() const { return display_text_; }

  bool HasMnemonic() const { return length_ > 0; }
  // The mnemonic character, lower-cased if it is an ASCII letter; 0 if there
  // is none (or it isn't ASCII).
  char GetMnemonic() const;

  // The display text before the mnemonic, and the mnemonic itself (one UTF-8
  // sequence). Empty without one.
  std::string_view GetTextBeforeMnemonic() const;
  std::string_view GetMnemonicText() const;

private:
  // Works out everything below from text_.
  void Parse();

  std::string text_;
  bool has_markers_ = false;

  std::string display_text_;
  // The mnemonic in display_text_, in bytes. Length 0 when there is none.
  std::size_t offset_ = 0;
  std::size_t length_ = 0;
};

} // namespace NC::Winland::Draw::Controls

#endif
