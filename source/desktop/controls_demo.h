#ifndef WINLAND_DESKTOP_CONTROLS_DEMO_H_
#define WINLAND_DESKTOP_CONTROLS_DEMO_H_

#include "draw/controls/control.h"
#include "draw/controls/frame.h"
#include "draw/controls/label.h"
#include "draw/controls/menu_bar.h"
#include "draw/controls/scroll_area.h"
#include "draw/surface.h"
#include "draw/text/font.h"

#include <memory>
#include <string>
#include <vector>

namespace NC::Winland::Desktop {

class DemoPanel;
class WindowManager;

// A window with every control there is, for trying them out: a menu bar, a
// workspace with child frames (the panels), and a status line that tells what
// was done last. The panels are in controls_demo.cpp; to try a new control,
// add it to one of them, or add a panel.
class ControlsDemo {
public:
  // The window goes into `root`, hidden, drawing into `surface`. `font` is
  // for titles and menus, `light` for list and icon views, and `control` for
  // the other controls.
  ControlsDemo(Draw::Controls::Control &root, WindowManager &windows,
               std::unique_ptr<Draw::Surface> surface,
               std::shared_ptr<Draw::Text::Font> font,
               std::shared_ptr<Draw::Text::Font> light,
               std::shared_ptr<Draw::Text::Font> control);
  // The callbacks hold a pointer to us.
  ControlsDemo(const ControlsDemo &) = delete;
  ControlsDemo &operator=(const ControlsDemo &) = delete;
  ~ControlsDemo();

  // Shows the window in front, wherever it was.
  void Open();

  // Places the parts of the window. Call when the font changed.
  void Layout();

private:
  void OnMinimize();
  // Just hides the window.
  void OnClose();
  void SetStatus(std::string text);
  void ToggleStatusLine();

  // Puts the panel in the workspace and the Window menu.
  void AddPanel(std::unique_ptr<DemoPanel> panel, Draw::Controls::Menu &menu);
  void ShowPanel(DemoPanel &panel);
  void HidePanel(DemoPanel &panel);

  WindowManager &windows_;
  Draw::Controls::Frame frame_;
  Draw::Controls::MenuBar menu_bar_; // before the panels: must outlive them
  Draw::Controls::Label status_;
  Draw::Controls::Label status_line_; // the black line above it
  Draw::Controls::ScrollArea workspace_;
  std::vector<std::unique_ptr<DemoPanel>> panels_;
  // Items that get check marks; in menu_bar_.
  Draw::Controls::MenuItem *status_item_ = nullptr;
  std::vector<Draw::Controls::MenuItem *> layout_items_;
};

} // namespace NC::Winland::Desktop

#endif
