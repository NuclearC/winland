#ifndef WINLAND_APP_WINDOW_H_
#define WINLAND_APP_WINDOW_H_

#include "app/pointer.h"
#include "app/shell_client.h"
#include "draw/buffer.h"
#include "draw/controls/control.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::App {

// An SDL window showing a tree of controls: gives them their size and input,
// and shows what they draw. Application has them, and the events.
//
// They draw into an ARGB8888 backbuffer of our own that is blitted to the
// window surface, which may be in another format.
class Window {
public:
  Window(Pointer &pointer, ShellClient &shell)
      : pointer_(pointer), shell_(shell) {}
  Window(const Window &) = delete;
  Window &operator=(const Window &) = delete;
  ~Window();

  bool Create(const std::string &title, Draw::Controls::Size size);
  // One that can't be resized and is modal to `owner`, which must outlive it.
  bool CreateDialog(const std::string &title, Draw::Controls::Size size,
                    Window &owner);
  // Does nothing if it has that size.
  void Resize(Draw::Controls::Size size);
  void SetTitle(const std::string &title);
  // What the compositor shows for the window, e.g. when it is minimized.
  // Square, 32 pixels each way for winland. Under compositors that don't take
  // icons, nothing happens. Null is ignored.
  void SetIcon(const std::shared_ptr<const Draw::Buffer> &icon);
  // Whether the controls have a menu bar: Alt is for that then, and not for the
  // system menu. MainView does this by itself. Only does something under
  // winland.
  void SetHasMenuBar(bool has_menu_bar);
  // What else to show in the window's system menu. Only under winland.
  void SetSystemMenuItems(std::vector<SystemMenuItem> items);
  // Asks the compositor to open the window's system menu.
  void ShowSystemMenu();

  // Fills the window with `root`. Call once, before anything below.
  void SetRoot(Draw::Controls::Control &root);

  // Called when the user wants to close it. Replaces what that does by default:
  // quit, for the main window.
  void SetOnCloseRequested(std::function<void()> on_close_requested) {
    on_close_requested_ = std::move(on_close_requested);
  }
  // Asks for it to be destroyed, once that is safe. For use in the controls'
  // callbacks.
  void Close() { closed_ = true; }
  bool IsClosed() const { return closed_; }

  bool Owns(const SDL_Window *window) const { return window == window_; }
  // Handles an event for this window. While it is `blocked` by a modal one, it
  // takes no input.
  void HandleEvent(const SDL_Event &event, bool blocked);
  // Shows what changed, if anything did.
  void Update();
  // Draws everything again on the next Update.
  void RedrawAll();

private:
  Draw::Controls::Size GetSize() const;
  // Tells winland, if it is there, about the menus.
  void UpdateMenus();
  // Keys, text and the mouse.
  void HandleInput(const SDL_Event &event);
  // Passes typed UTF-8 text on, as key presses.
  void SendText(const char *text);
  // Passes pointer input on, and shows the pointer the controls then want.
  void DispatchPointer(const Draw::Controls::Input &input);
  // Clears to the background, paints the controls and shows the result.
  void Present();

  SDL_Window *window_ = nullptr;
  SDL_Surface *backbuffer_ = nullptr;
  std::unique_ptr<ShellWindow> shell_window_; // null without winland
  bool has_menu_bar_ = false;
  std::vector<SystemMenuItem> system_menu_items_;
  Pointer &pointer_;
  ShellClient &shell_;
  Draw::Controls::Control *root_ = nullptr;
  std::function<void()> on_close_requested_;
  bool closed_ = false;
  // Show everything again even if no control changed.
  bool force_redraw_ = true;
};

} // namespace NC::Winland::App

#endif
