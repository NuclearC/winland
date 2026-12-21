#ifndef WINLAND_DRAW_CONTROLS_FRAME_SYSTEM_MENU_BOX_H_
#define WINLAND_DRAW_CONTROLS_FRAME_SYSTEM_MENU_BOX_H_

#include "draw/controls/control.h"

namespace NC::Winland::Draw::Controls {

class Frame;

// The box at the left of a frame's caption that opens its system menu: grey,
// with a bar like a menu item (shorter in a child frame), and a black line on
// its right. Drawn dark while the menu is open.
class SystemMenuBox : public Control {
public:
  explicit SystemMenuBox(Frame &frame) : frame_(frame) {}

  // Drawn dark too: it was reached with the keyboard.
  void SetHighlighted(bool highlighted) {
    SetAndRedraw(highlighted_, highlighted);
  }

protected:
  void Draw(Canvas &cv) override;
  // Opaque: no caption drag from here.
  bool OnMotion(const Input & /*input*/) override { return true; }
  bool OnButton(const Input &input) override;

private:
  Frame &frame_;
  bool highlighted_ = false;
};

} // namespace NC::Winland::Draw::Controls

#endif
