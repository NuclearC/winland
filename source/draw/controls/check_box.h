#ifndef WINLAND_DRAW_CONTROLS_CHECK_BOX_H_
#define WINLAND_DRAW_CONTROLS_CHECK_BOX_H_

#include "draw/controls/button.h"

namespace NC::Winland::Draw::Controls {

// An option to turn on or off: a small white box with its text to the right. A
// cross in the box means it is on.
//
//   CheckBox wrap;
//   wrap.SetFont(font);
//   wrap.SetText("Wrap lines");
//   wrap.SetOnClick([&] { view.SetWrap(wrap.IsChecked()); });
//
// Clicking anywhere on it, text included, switches it, as does Space while it
// has the focus. Pressing works as on a Button; the box has a thicker outline
// meanwhile. The click callback runs after it was switched.
class CheckBox : public Button {
public:
  bool IsChecked() const { return checked_; }
  // Doesn't call the callback.
  void SetChecked(bool checked);

  // Fits the box and the text.
  Size GetPreferredSize(Size available) const override;

protected:
  void Draw(Canvas &cv) override;
  // Not Enter: that is for buttons.
  bool OnKey(const Input &input) override;
  bool TakesEnter() const override { return false; }
  void Click() override;

private:
  bool checked_ = false;
};

} // namespace NC::Winland::Draw::Controls

#endif
