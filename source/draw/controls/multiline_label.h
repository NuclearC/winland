#ifndef WINLAND_DRAW_CONTROLS_MULTILINE_LABEL_H_
#define WINLAND_DRAW_CONTROLS_MULTILINE_LABEL_H_

#include "draw/controls/label.h"
#include "draw/controls/text/font_cache.h"
#include "draw/text/font.h"

#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// A label whose text is wrapped to its width, between words where possible. A
// '\n' in the text always starts a new line. The text starts at the top; what
// doesn't fit at the bottom is clipped.
//
//   MultilineLabel label("Some long text.\n\nAnother paragraph.");
//   label.SetFont(font);
//   label.SizeToText(200); // 200 pixels wide, and as high as it takes
//
// In a ScrollView it is as wide as the view and scrolls vertically.
class MultilineLabel : public Label {
public:
  MultilineLabel() = default;
  explicit MultilineLabel(std::string text) { SetText(std::move(text)); }

  // Makes the label this wide, and as high as its text then is with the
  // current font. Does nothing without a font.
  void SizeToText(int width);

  // The width available, and the height the text takes when wrapped to that.
  Size GetPreferredSize(Size available) const override;

protected:
  void Draw(Canvas &cv) override;
  void OnTextChanged() override;
  void OnFontChanged() override { NotifyPreferredSizeChanged(); }

private:
  // The text wrapped to `width` and rendered, top to bottom. Empty lines have
  // empty masks.
  const std::vector<Text::RenderedText> &GetLines(int width) const;

  mutable FontCache<std::vector<Text::RenderedText>> lines_;
  mutable int lines_width_ = 0; // what lines_ are wrapped to
};

} // namespace NC::Winland::Draw::Controls

#endif
