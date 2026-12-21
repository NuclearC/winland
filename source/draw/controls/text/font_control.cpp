#include "font_control.h"

#include <set>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {
namespace {

// Every one there is, in a tree or not (e.g. closed menus).
std::set<FontControl *> &AllControls() {
  static std::set<FontControl *> controls;
  return controls;
}

} // namespace

FontControl::FontControl() { AllControls().insert(this); }

FontControl::~FontControl() { AllControls().erase(this); }

void FontControl::SetFont(std::shared_ptr<Text::Font> font) {
  if (font == font_) {
    return;
  }
  font_ = std::move(font);
  OnFontChanged();
  RequestRedraw();
}

void FontControl::ReplaceFont(const std::shared_ptr<Text::Font> &from,
                              const std::shared_ptr<Text::Font> &to) {
  // A copy: adapting to the font may make or destroy controls.
  const std::vector<FontControl *> controls(AllControls().begin(),
                                            AllControls().end());
  for (FontControl *control : controls) {
    if (AllControls().contains(control) && control->font_ == from) {
      control->SetFont(to);
    }
  }
}

} // namespace NC::Winland::Draw::Controls
