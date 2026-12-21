#include "menu_entry.h"

#include "draw/theme.h"

#include <utility>

namespace NC::Winland::Draw::Controls {

MenuEntry::MenuEntry(std::string text) {
  SetTakesMnemonics(true);
  SetText(std::move(text));
}

void MenuEntry::SetHighlighted(bool highlighted) {
  SetAndRedraw(highlighted_, highlighted);
}

void MenuEntry::DrawHighlight(Canvas &cv) const {
  if (highlighted_) {
    cv.FillRect(Theme::Get().selection, GetAbsoluteBounds());
  }
}

Color const &MenuEntry::GetTextColor() const {
  return Theme::Get().GetTextColor(IsEnabled(), highlighted_);
}

} // namespace NC::Winland::Draw::Controls
