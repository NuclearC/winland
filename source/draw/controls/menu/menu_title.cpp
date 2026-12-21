#include "menu_title.h"

#include <utility>

namespace NC::Winland::Draw::Controls {
namespace {

constexpr int kPaddingX = 7; // left and right of the text

} // namespace

MenuTitle::MenuTitle(std::string text) : MenuEntry(std::move(text)) {}

int MenuTitle::GetPreferredWidth() const {
  return MeasureText() + 2 * kPaddingX;
}

void MenuTitle::Draw(Canvas &cv) {
  DrawHighlight(cv);
  DrawText(cv, GetTextColor(), GetAbsoluteBounds(), TextAlign::kCenter);
}

} // namespace NC::Winland::Draw::Controls
