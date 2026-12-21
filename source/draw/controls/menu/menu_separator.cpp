#include "menu_separator.h"

#include "draw/theme.h"

namespace NC::Winland::Draw::Controls {

void MenuSeparator::Draw(Canvas &cv) {
  const Rectangle bounds = GetAbsoluteBounds();
  cv.FillRect(
      Theme::Get().line,
      MakeRect(bounds.x, bounds.y + bounds.height / 2, bounds.width, 1));
}

} // namespace NC::Winland::Draw::Controls
