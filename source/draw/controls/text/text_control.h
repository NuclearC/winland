#ifndef WINLAND_DRAW_CONTROLS_TEXT_TEXT_CONTROL_H_
#define WINLAND_DRAW_CONTROLS_TEXT_TEXT_CONTROL_H_

#include "draw/controls/text/font_control.h"
#include "draw/controls/text/mnemonic_text.h"
#include "draw/controls/text/text_cache.h"

#include <string>

namespace NC::Winland::Draw::Controls {

// How text sits in its area horizontally. It is always centred vertically.
enum class TextAlign { kLeft, kCenter, kRight };

// A control that shows a line of text: a frame's caption, a button's label.
// Where and how it is drawn is up to the derived class (DrawText).
class TextControl : public FontControl {
public:
  // UTF-8 text shown by the control, as set: with the mnemonic markers, if
  // the control takes them (see MnemonicText).
  const std::string &GetText() const { return text_.GetText(); }
  void SetText(std::string text);
  // The text as shown: GetText() without the mnemonic markers. What to
  // measure for layout.
  const std::string &GetDisplayText() const { return text_.GetDisplayText(); }

  // The mnemonic character, lower-cased if it is an ASCII letter; 0 if there
  // is none (or it isn't ASCII).
  char GetMnemonic() const { return text_.GetMnemonic(); }

protected:
  TextControl() = default;

  // Called after the text changed, e.g. to lay it out again.
  virtual void OnTextChanged() {}

  // Makes the control read `&` in its text as a mnemonic marker. Off by
  // default: the text shows as it is.
  void SetTakesMnemonics(bool takes);

  // Width of the display text; 0 without a font.
  int MeasureText() const;

  // Draws the text in `area` (canvas coordinates) as `align` says, clipped
  // to it, with the mnemonic underlined when they are shown. Does nothing
  // with no font or empty text.
  void DrawText(Canvas &cv, Color const &color, Rectangle const &area,
                TextAlign align) const;

  void OnShowMnemonicsChanged() override;

private:
  MnemonicText text_;
  mutable TextCache rendered_;
};

} // namespace NC::Winland::Draw::Controls

#endif
