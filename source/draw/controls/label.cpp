#include "label.h"

#include "draw/theme.h"

namespace NC::Winland::Draw::Controls {
namespace {

bool SameColor(Color const &a, Color const &b) {
  return a.red == b.red && a.green == b.green && a.blue == b.blue &&
         a.alpha == b.alpha;
}

bool SameColor(std::optional<Color> const &a, std::optional<Color> const &b) {
  return a && b ? SameColor(*a, *b) : a.has_value() == b.has_value();
}

} // namespace

void Label::SetAlign(TextAlign align) { SetAndRedraw(align_, align); }

void Label::SetColor(std::optional<Color> color) {
  if (!SameColor(color, color_)) {
    color_ = color;
    RequestRedraw();
  }
}

void Label::SetBackground(std::optional<Color> background) {
  if (theme_background_ || !SameColor(background, background_)) {
    theme_background_ = nullptr;
    background_ = background;
    RequestRedraw();
  }
}

void Label::SetBackground(ThemeColor background) {
  background_.reset();
  theme_background_ = background;
  RequestRedraw();
}

void Label::SizeToText() {
  if (GetFont()) {
    SetSize(MakeSize(MeasureText(), GetLineHeight()));
  }
}

void Label::DrawBackground(Canvas &cv) const {
  if (theme_background_) {
    cv.FillRect(Theme::Get().*theme_background_, GetAbsoluteBounds());
  } else if (background_) {
    cv.FillRect(*background_, GetAbsoluteBounds());
  }
}

Color const &Label::GetTextColor() const {
  const Theme &theme = Theme::Get();
  if (!IsEnabled()) {
    return theme.disabled_text;
  }
  return color_ ? *color_ : theme.text;
}

void Label::Draw(Canvas &cv) {
  DrawBackground(cv);
  DrawText(cv, GetTextColor(), GetAbsoluteBounds(), align_);
}

} // namespace NC::Winland::Draw::Controls
