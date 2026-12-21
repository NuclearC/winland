#ifndef WINLAND_DRAW_CONTROLS_FRAME_SYSTEM_MENU_H_
#define WINLAND_DRAW_CONTROLS_FRAME_SYSTEM_MENU_H_

#include "draw/controls/menu.h"

#include <functional>

namespace NC::Winland::Draw::Controls {

class Frame;

// A frame's system menu: Restore, Move, Size, Minimize, Maximize and Close,
// and whatever the frame's owner adds below them.
class SystemMenu : public Menu {
public:
  explicit SystemMenu(Frame &frame);

  // Greys out the standard items that don't apply to the frame right now.
  // `unminimize` shows the frame again if it is minimized, which Restore and
  // Maximize then do first; empty if it isn't.
  void UpdateItems(std::function<void()> unminimize = {});
  // Whether it was last opened for the icon of the minimized frame.
  bool IsForIcon() const { return static_cast<bool>(unminimize_); }

private:
  // Move and Size follow the pointer until the next click, as if the
  // caption / the bottom-right corner had been grabbed where the menu was
  // clicked.
  void StartMove();
  void StartResize();
  void Restore();
  void Maximize();

  Frame &frame_;
  std::function<void()> unminimize_;
  // Owned by the menu.
  MenuItem *restore_, *move_, *size_, *minimize_, *maximize_, *close_;
};

} // namespace NC::Winland::Draw::Controls

#endif
