#ifndef WINLAND_DESKTOP_WELCOME_WINDOW_H_
#define WINLAND_DESKTOP_WELCOME_WINDOW_H_

#include "draw/controls/button.h"
#include "draw/controls/control.h"
#include "draw/controls/frame.h"
#include "draw/controls/label.h"
#include "draw/surface.h"
#include "draw/text/font.h"

#include <memory>

namespace NC::Winland::Desktop {

class WindowManager;

// The "Hello" window shown at startup. One of the compositor's own, not a
// client's.
class WelcomeWindow {
public:
  // Shows the window centered in `root`, drawing into `surface`. `font` is
  // for the title, `control_font` for what is inside.
  WelcomeWindow(Draw::Controls::Control &root, WindowManager &windows,
                std::unique_ptr<Draw::Surface> surface,
                std::shared_ptr<Draw::Text::Font> font,
                std::shared_ptr<Draw::Text::Font> control_font);
  // The callbacks hold a pointer to us.
  WelcomeWindow(const WelcomeWindow &) = delete;
  WelcomeWindow &operator=(const WelcomeWindow &) = delete;

  // Call when the font changed.
  void Layout();

private:
  void OnMinimize();
  // Close (system menu, Alt+F4) just hides the window.
  void OnClose();
  void OnOkClicked();

  WindowManager &windows_;
  Draw::Controls::Frame frame_;
  Draw::Controls::Button button_;
  Draw::Controls::Label label_;
};

} // namespace NC::Winland::Desktop

#endif
