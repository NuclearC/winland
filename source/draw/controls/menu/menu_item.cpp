#include "menu_item.h"

#include "draw/controls/menu/menu_metrics.h"

#include <iterator>

namespace NC::Winland::Draw::Controls {
namespace {

constexpr int kPaddingY = 1; // above and below the text

// The check mark: in each column a short vertical line, starting at this row.
constexpr int kCheckStrokes[] = {1, 2, 3, 2, 3, 3, 3, 3};
constexpr int kCheckRows[] = {5, 5, 6, 8, 6, 4, 2, 0};
constexpr int kCheckWidth = 8;
constexpr int kCheckHeight = 10;

} // namespace

MenuItem::MenuItem(std::string text, std::function<void()> on_click)
    : MenuEntry(std::move(text)), on_click_(std::move(on_click)) {}

void MenuItem::Click() {
  if (IsSelectable() && on_click_) {
    on_click_();
  }
}

void MenuItem::SetShortcutText(std::string shortcut) {
  if (SetAndRedraw(shortcut_, std::move(shortcut))) {
    rendered_shortcut_.Invalidate();
  }
}

void MenuItem::SetChecked(bool checked) {
  SetAndRedraw(checked_, checked);
}

int MenuItem::GetShortcutWidth() const {
  const auto &font = GetFont();
  return font && !shortcut_.empty() ? font->MeasureWidth(shortcut_) : 0;
}

int MenuItem::GetPreferredHeight() const {
  return GetLineHeight() + 2 * kPaddingY;
}

void MenuItem::DrawCheck(Canvas &cv, Color const &color) const {
  const Rectangle bounds = GetAbsoluteBounds();
  const int left = bounds.x + (MenuMetrics::kTextLeft - kCheckWidth) / 2;
  const int top = bounds.y + (bounds.height - kCheckHeight) / 2;
  for (int column = 0; column < kCheckWidth; ++column) {
    cv.FillRect(color, MakeRect(left + column, top + kCheckRows[column], 1,
                                kCheckStrokes[column]));
  }
}

void MenuItem::Draw(Canvas &cv) {
  const Rectangle bounds = GetAbsoluteBounds();
  const Color &color = GetTextColor();
  DrawHighlight(cv);
  if (checked_) {
    DrawCheck(cv, color);
  }

  // The shortcut column is right-aligned; the text gets what is left of
  // the item, so a long text is cut off rather than drawn over it.
  const int right = bounds.width - MenuMetrics::kTextRight;
  const int text_width =
      right - MenuMetrics::kTextLeft -
      MenuMetrics::GetShortcutColumnWidth(GetShortcutWidth());
  DrawText(cv, color,
           MakeRect(bounds.x + MenuMetrics::kTextLeft, bounds.y, text_width,
                    bounds.height),
           TextAlign::kLeft);

  if (const auto *shortcut = rendered_shortcut_.Get(GetFont(), shortcut_)) {
    const int x = bounds.x + right - shortcut->mask.GetWidth();
    const int y = bounds.y + (bounds.height - shortcut->mask.GetHeight()) / 2;
    cv.DrawMask(color, shortcut->mask, static_cast<int16_t>(x),
                static_cast<int16_t>(y), bounds);
  }
}

} // namespace NC::Winland::Draw::Controls
