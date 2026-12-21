#ifndef WINLAND_DRAW_CONTROLS_LABEL_H_
#define WINLAND_DRAW_CONTROLS_LABEL_H_

#include "draw/controls/text/text_control.h"
#include "draw/theme.h"

#include <optional>
#include <string>
#include <utility>

namespace NC::Winland::Draw::Controls {

// A line of static text. Draws only the text by default, so whatever is
// behind shows around it; give it a background to fill its rectangle.
// Greyed out when disabled. Takes no input: clicks go to what is behind. For
// more than a line, see MultilineLabel.
class Label : public TextControl {
public:
  Label() = default;
  explicit Label(std::string text) { SetText(std::move(text)); }

  // Where the text sits in the label horizontally; it is always centred
  // vertically. Left by default.
  TextAlign GetAlign() const { return align_; }
  void SetAlign(TextAlign align);

  // Of the text. None is the theme's text colour, the default.
  void SetColor(std::optional<Color> color);

  // Fills the label's rectangle behind the text. None by default.
  void SetBackground(std::optional<Color> background);
  // The same with one of the theme's colours, following the theme.
  void SetBackground(ThemeColor background);

  // Resizes the label to fit its text with the current font (one line
  // high). Does nothing without a font.
  void SizeToText();

protected:
  void Draw(Canvas &cv) override;

  // Fills the label, if it has a background.
  void DrawBackground(Canvas &cv) const;
  // What to draw the text in now.
  Color const &GetTextColor() const;

private:
  TextAlign align_ = TextAlign::kLeft;
  std::optional<Color> color_;
  std::optional<Color> background_;
  ThemeColor theme_background_ = nullptr; // instead of background_, if set
};

} // namespace NC::Winland::Draw::Controls

#endif
