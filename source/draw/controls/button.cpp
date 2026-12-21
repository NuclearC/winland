#include "button.h"

#include "draw/controls/painting.h"
#include "draw/theme.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <cstdint>

namespace NC::Winland::Draw::Controls {

void Button::SetPressed(bool pressed) { SetAndRedraw(pressed_, pressed); }

bool Button::OnMotion(const Input &input) {
  if (!HasPointerCapture()) {
    return false;
  }
  SetPressed(HitTest(input.cursor));
  return true;
}

bool Button::OnButton(const Input &input) {
  if (!input.IsLeftButton()) {
    return false;
  }
  if (input.IsPress()) {
    // Only reaches us when the press is on the button (or we already hold
    // the capture).
    if (TakesFocus()) {
      Focus();
    }
    SetPressed(true);
    CapturePointer();
    return true;
  }
  if (!HasPointerCapture()) {
    return false;
  }
  const bool clicked = pressed_;
  SetPressed(false);
  ReleasePointer();
  if (clicked) {
    Click(); // last: it may change or tear down the UI
  }
  return true;
}

bool Button::OnKey(const Input &input) {
  const auto &key = input.args.key;
  const bool clicks = IsEnterKey(key.keysym) || key.keysym == XKB_KEY_space;
  // With modifiers it may be a shortcut, e.g. Alt+Space.
  constexpr std::uint32_t kNotWith = KeyModifier::kCtrl | KeyModifier::kAlt;
  if (!HasFocus() || !clicks || (key.modifiers & kNotWith)) {
    return false;
  }
  if (key.pressed) {
    Click();
  }
  return true;
}

void Button::PerformClick() {
  if (IsEnabled()) {
    Click();
  }
}

bool Button::ShowsAsDefault() const {
  if (HasFocus()) {
    return true;
  }
  const auto *focused = dynamic_cast<const Button *>(GetFocused());
  return default_ && !(focused && focused->TakesEnter());
}

void Button::Click() {
  if (on_click_) {
    on_click_();
  }
}

void Button::OnCaptureLost() { SetPressed(false); }

void Button::Draw(Canvas &cv) {
  const Rectangle bounds = GetAbsoluteBounds();
  const bool push = style_ == Style::kPush;
  const int min_size = push ? 8 : 4;
  if (bounds.width < min_size || bounds.height < min_size) {
    return;
  }

  const Bevel bevel = pressed_ ? Bevel::kSunken : Bevel::kRaised;
  if (push) {
    DrawPushButtonBox(cv, bounds, bevel, ShowsAsDefault());
  } else {
    DrawButtonBox(cv, bounds, bevel);
  }

  // The label is clipped to the same area for either style: a push
  // button's bevel would leave too little height for a line of text in a low
  // button. Pressed buttons shift it 1px down and right so it looks pushed in.
  const int shift = pressed_ ? 1 : 0;
  DrawLabel(cv, Theme::Get().GetTextColor(IsEnabled()),
            Offset(Inset(bounds, 2), MakePoint(shift, shift)));
  if (push && HasFocus()) {
    DrawFocus(cv, Offset(bounds, MakePoint(shift, shift)));
  }
}

void Button::DrawFocus(Canvas &cv, Rectangle const &bounds) const {
  constexpr int kPaddingX = 3;             // between the text and the dots
  const Rectangle face = Inset(bounds, 4); // inside the outline and bevel
  const int width = std::min<int>(face.width, MeasureText() + 2 * kPaddingX);
  const int height = std::min<int>(face.height, GetLineHeight());
  DrawFocusRect(cv, Theme::Get().text,
                CenterIn(face, width, height));
}

void Button::DrawLabel(Canvas &cv, Color const &color, Rectangle const &area) {
  DrawText(cv, color, area, TextAlign::kCenter);
}

} // namespace NC::Winland::Draw::Controls
