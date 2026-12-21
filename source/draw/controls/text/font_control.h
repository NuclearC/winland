#ifndef WINLAND_DRAW_CONTROLS_TEXT_FONT_CONTROL_H_
#define WINLAND_DRAW_CONTROLS_TEXT_FONT_CONTROL_H_

#include "draw/controls/control.h"
#include "draw/text/font.h"

#include <memory>

namespace NC::Winland::Draw::Controls {

// A control that uses a font, for itself or for what it holds. Controls with
// a text of their own are TextControls.
class FontControl : public Control {
public:
  ~FontControl() override;

  // With no font set, text is not drawn.
  const std::shared_ptr<Text::Font> &GetFont() const { return font_; }
  void SetFont(std::shared_ptr<Text::Font> font);

  // Gives `to` to every control in the program that has `from`.
  static void ReplaceFont(const std::shared_ptr<Text::Font> &from,
                          const std::shared_ptr<Text::Font> &to);

protected:
  FontControl();

  // Called after the font changed, e.g. to pass it on to children or lay
  // them out again.
  virtual void OnFontChanged() {}

  // Height of a line of text; 0 without a font.
  int GetLineHeight() const { return font_ ? font_->GetLineHeight() : 0; }

private:
  std::shared_ptr<Text::Font> font_;
};

} // namespace NC::Winland::Draw::Controls

#endif
