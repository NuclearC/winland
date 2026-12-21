#include "check_box.h"

#include "draw/controls/painting.h"
#include "draw/theme.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>

namespace NC::Winland::Draw::Controls {
namespace {

constexpr int kBoxSize = 13;     // with the outline
constexpr int kGap = 6;          // between the box and the text
constexpr int kFocusPadding = 2; // between the text and the dots, sideways
constexpr int kTextLeft = kBoxSize + kGap;

} // namespace

void CheckBox::SetChecked(bool checked) {
  SetAndRedraw(checked_, checked);
}

Size CheckBox::GetPreferredSize(Size /*available*/) const {
  return MakeSize(kTextLeft + MeasureText() + kFocusPadding,
                  std::max(kBoxSize, GetLineHeight()));
}

bool CheckBox::OnKey(const Input &input) {
  return input.args.key.keysym == XKB_KEY_space && Button::OnKey(input);
}

void CheckBox::Click() {
  SetChecked(!checked_);
  Button::Click(); // last: the callback may change or tear down the UI
}

void CheckBox::Draw(Canvas &cv) {
  const Theme &theme = Theme::Get();
  const Rectangle bounds = GetAbsoluteBounds();
  const Color &color = theme.GetTextColor(IsEnabled());

  const Rectangle box =
      MakeRect(bounds.x, bounds.y + (bounds.height - kBoxSize) / 2, kBoxSize,
               kBoxSize);
  cv.FillRect(color, box);
  cv.FillRect(theme.window, Inset(box, IsPressed() ? 2 : 1));
  if (checked_) {
    // Both diagonals, from corner to corner.
    for (int i = 0; i < kBoxSize; ++i) {
      cv.FillRect(color, MakeRect(box.x + i, box.y + i, 1, 1));
      cv.FillRect(color, MakeRect(box.x + kBoxSize - 1 - i, box.y + i, 1, 1));
    }
  }

  DrawText(cv, color,
           MakeRect(bounds.x + kTextLeft, bounds.y, bounds.width - kTextLeft,
                    bounds.height),
           TextAlign::kLeft);
  if (HasFocus()) {
    const int height = std::min<int>(bounds.height, GetLineHeight());
    DrawFocusRect(cv, color,
                  MakeRect(bounds.x + kTextLeft - kFocusPadding,
                           bounds.y + (bounds.height - height) / 2,
                           MeasureText() + 2 * kFocusPadding, height));
  }
}

} // namespace NC::Winland::Draw::Controls
