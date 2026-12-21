#include "system_menu_box.h"

#include "draw/controls/frame.h"
#include "draw/theme.h"

namespace NC::Winland::Draw::Controls {
namespace {

constexpr int kBarWidth = 13;
constexpr int kChildBarWidth = 7; // a child frame's bar is shorter
constexpr int kBarHeight = 3;

} // namespace

void SystemMenuBox::Draw(Canvas &cv) {
  const Rectangle bounds = GetAbsoluteBounds();
  const int face_w = bounds.width - 1; // the rest is the line
  const Rectangle face = MakeRect(bounds.x, bounds.y, face_w, bounds.height);

  const bool active = highlighted_ || frame_.GetSystemMenu().IsOpen();

  const auto &back = active ? Theme::Get().bevel_dark : Theme::Get().face;

  cv.FillRect(back, face);
  cv.FillRect(Theme::Get().line,
              MakeRect(bounds.x + face_w, bounds.y, 1, bounds.height));

  const int bar_w =
      frame_.GetFlags().HasAny(FrameFlag::kChild) ? kChildBarWidth : kBarWidth;
  const Rectangle bar = CenterIn(face, bar_w, kBarHeight);

  const auto &bar_offseted =
      active ? Theme::Get().face : Theme::Get().bevel_dark;
  const auto &bar_line = active ? Theme::Get().line : Theme::Get().window;
  const auto &bar_stroke = active ? Theme::Get().window : Theme::Get().line;

  cv.FillRect(bar_offseted, Offset(bar, {1, 1}));
  cv.FillRect(bar_line, bar);
  cv.StrokeRect(bar_stroke, bar);
}

bool SystemMenuBox::OnButton(const Input &input) {
  if (input.IsPress() && input.IsLeftButton()) {
    frame_.OpenSystemMenu();
  }
  return true;
}

} // namespace NC::Winland::Draw::Controls
