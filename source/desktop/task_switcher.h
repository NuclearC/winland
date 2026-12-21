#ifndef WINLAND_DESKTOP_TASK_SWITCHER_H_
#define WINLAND_DESKTOP_TASK_SWITCHER_H_

#include "backend/event/event.h"
#include "desktop/app_icons.h"
#include "draw/controls/text/text_control.h"
#include "draw/text/font.h"

#include <memory>
#include <vector>

namespace NC::Winland::Draw::Controls {
class Frame;
} // namespace NC::Winland::Draw::Controls

namespace NC::Winland::Desktop {

class WindowManager;

// Alt+Tab: while Alt is held, a box in the middle of the screen shows the icon
// and title of the window to switch to. Tab goes on to the next one, with Shift
// to the previous; releasing Alt switches to it, Escape stays.
//
// The order is the windows on screen, topmost first, so a single Alt+Tab goes
// back to the last one used; then the minimized ones, which are restored.
class TaskSwitcher : public Draw::Controls::TextControl {
public:
  // The box goes into `root`, hidden.
  TaskSwitcher(Draw::Controls::Control &root, WindowManager &windows,
               std::shared_ptr<Draw::Text::Font> font);

  // Give it every key before anyone else. Returns whether it used it; it uses
  // all of them while switching.
  bool HandleKey(const Backend::Event::Payload &args);

protected:
  void Draw(Draw::Canvas &cv) override;
  // It has the pointer while it shows, so nothing else can be clicked.
  bool OnInput(const Draw::Controls::Input & /*input*/) override {
    return true;
  }

private:
  // Takes the keyboard from the active window. False without any windows.
  bool Start();
  // Selects the next window (+1) or the previous one (-1) and shows it.
  void Move(int direction);
  // Switches to `frame`, if it is still there.
  void Finish(Draw::Controls::Frame *frame);

  WindowManager &windows_;
  bool switching_ = false;
  // Escape was pressed: waiting for Alt to be released.
  bool cancelled_ = false;
  // Only compared until found in WindowManager::GetFrames again: windows may
  // go away meanwhile.
  std::vector<Draw::Controls::Frame *> order_;
  Draw::Controls::Frame *selected_ = nullptr;
  Draw::Controls::Frame *active_before_ = nullptr;
  AppIcons::Icon icon_;
};

} // namespace NC::Winland::Desktop

#endif
