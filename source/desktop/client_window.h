#ifndef WINLAND_DESKTOP_CLIENT_WINDOW_H_
#define WINLAND_DESKTOP_CLIENT_WINDOW_H_

#include "backend/scene/window.h"
#include "backend/shell/toplevel.h"
#include "desktop/app_icons.h"
#include "desktop/client_view.h"
#include "draw/controls/frame.h"
#include "draw/text/font.h"

#include <cstddef>
#include <memory>

namespace NC::Winland::Desktop {

class WindowManager;

// A client's window on the desktop: its toplevel, the Frame around it, and
// the ClientView over the frame's client area. Keeps them in step:
//
//  - the client's committed size decides the frame's size;
//  - the user resizing / maximizing the frame asks the client for the new
//    client-area size;
//  - activating the frame gives the client the keyboard;
//  - the client's requests (move, resize, maximize, title) drive the frame;
//  - a window the client made modal to another gets a dialog's frame, over the
//    middle of that one, which gets no input meanwhile (Frame::SetModalOwner).
//
// SIMPLE FOR NOW: the frame resizes at once and the client catches up when
// it commits (commits older than our last request are ignored, using the
// configure serials), so during a resize the client area can briefly show
// the frame's background around the client. Doing it properly means keeping
// the frame at its old size until the client commits the new one, and then
// redrawing both in the same output frame; OnLayoutChanged / OnCommit are
// where that goes.
class ClientWindow {
public:
  ClientWindow(WindowManager &manager,
               std::unique_ptr<Backend::Shell::Toplevel> toplevel,
               std::unique_ptr<Backend::Scene::Window> scene_window,
               std::shared_ptr<Draw::Text::Font> font);
  ClientWindow(const ClientWindow &) = delete;
  ClientWindow &operator=(const ClientWindow &) = delete;
  ~ClientWindow();

  // The client destroyed the window; this can be freed (not from inside
  // one of its own callbacks).
  bool IsClosed() const { return closed_; }

  Draw::Controls::Frame &GetFrame() { return frame_; }
  Backend::Shell::Toplevel &GetToplevel() { return *toplevel_; }
  // The client's own icon for it, ready to show. Null if it didn't give one.
  const AppIcons::Icon &GetIcon() const { return icon_; }

private:
  void OnMap();
  void OnUnmap();
  void OnCommit();
  void OnLayoutChanged();
  void OnRequestMenu();
  void OnIconChanged();

  // Gives the frame the flags and the owner the client's state asks for.
  void UpdateFrame();
  // Puts the client's own items in the system menu.
  void UpdateSystemMenu();
  // Where a new window goes.
  Draw::Controls::Point ChoosePosition();

  // The client's committed size, as a Size.
  Draw::Controls::Size GetClientSize() const;

  WindowManager &manager_;
  std::unique_ptr<Backend::Shell::Toplevel> toplevel_;
  // Owned by the frame's surface; kept to attach the client to it.
  Backend::Scene::Window *scene_window_;
  Draw::Controls::Frame frame_;
  ClientView view_; // child of frame_ (either may go first: they detach)

  AppIcons::Icon icon_;
  bool closed_ = false;
  // Set while the frame is being fitted to the client's own size, so that
  // doesn't turn into a request back to the client.
  bool following_client_ = false;
  bool told_maximized_ = false;
  bool modal_ = false;
  std::size_t standard_menu_items_; // in the system menu, before the client's
};

} // namespace NC::Winland::Desktop

#endif
