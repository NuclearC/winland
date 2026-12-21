#ifndef WINLAND_DESKTOP_SHELL_H_
#define WINLAND_DESKTOP_SHELL_H_

#include "backend/event/event.h"
#include "desktop/controls_demo.h"
#include "desktop/task_switcher.h"
#include "desktop/wallpaper.h"
#include "desktop/welcome_window.h"
#include "desktop/window_manager.h"
#include "draw/controls/control.h"
#include "draw/controls/icon_view.h"
#include "draw/controls/input.h"
#include "draw/controls/label.h"
#include "draw/controls/menu.h"
#include "draw/controls/multiline_label.h"
#include "draw/controls/text/theme_fonts.h"
#include "draw/surface.h"

#include <cstdint>
#include <memory>
#include <optional>

namespace NC::Winland::Backend {
class Backend;
} // namespace NC::Winland::Backend

namespace NC::Winland::Desktop {

// Everything on screen: the desktop with its wallpaper, icons and menu, and
// the windows on it. Takes the backend's input and draws the outputs' frames.
class Shell {
public:
  // Only keeps the reference to `backend`; it may be constructed later, but
  // before any other call.
  Shell(Backend::Backend &backend, Draw::Controls::ThemeFonts fonts);
  Shell(const Shell &) = delete;
  Shell &operator=(const Shell &) = delete;

  // Fits the desktop to the output it is on: when that is first known, when it
  // is replaced by another, or when windows may have been left on an output
  // that is gone. The first call creates the controls, so it must come before
  // anything below.
  void SetDesktopSize(int width, int height);
  // Shows everything in the new theme (Draw::Theme::Get).
  void OnThemeChanged();
  // Call when the backend is about to go: the controls may outlive it.
  void Detach();

  // A client made a window.
  void AddToplevel(std::unique_ptr<Backend::Shell::Toplevel> toplevel);

  // Input from the backend's devices. These return whether the backend should
  // go on with its default handling, e.g. pass the input on to a client.
  bool OnPointerMotion(const Backend::Event::Payload &args);
  bool OnPointerButton(const Backend::Event::Payload &args);
  bool OnPointerScroll(const Backend::Event::Payload &args);
  bool OnKey(const Backend::Event::Payload &args);

  // Draws one output's frame. `painted` is that output's memory of the root's
  // redraw serial it last drew; empty until the first draw.
  void DrawFrame(std::optional<std::uint64_t> &painted,
                 Backend::Event::Payload &args);

private:
  void Build();
  void BuildMenu();
  void BuildIcons();
  void BuildLabel();
  void FitIcons();
  void LoadWallpaper(); // the theme's
  void UpdateFonts();   // to the theme's
  // Opens the window for trying out the controls, made when first needed.
  void OpenControlsDemo();

  // A scene buffer for a control of its own, above the others.
  std::unique_ptr<Draw::Surface> CreateSurface();
  // The frame that has the focus, if any.
  Draw::Controls::Frame *FindActiveFrame();

  Backend::Backend &backend_;
  Draw::Controls::ThemeFonts fonts_;

  // Holds every window; input is dispatched from here.
  Draw::Controls::Control root_;
  // Opens on a right click on the desktop (where no window is).
  Draw::Controls::Menu menu_;
  std::unique_ptr<WelcomeWindow> welcome_;
  std::unique_ptr<ControlsDemo> controls_demo_;
  std::unique_ptr<Draw::Controls::MultilineLabel> label_;
  Wallpaper wallpaper_;
  // The icons on the desktop, behind every window.
  std::unique_ptr<Draw::Controls::IconView> icons_;
  // Turns backend events into control input; remembers the cursor position.
  Draw::Controls::InputTracker input_;
  // The clients' windows.
  std::unique_ptr<WindowManager> windows_;
  std::unique_ptr<TaskSwitcher> task_switcher_; // Alt+Tab
};

} // namespace NC::Winland::Desktop

#endif
