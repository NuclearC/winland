#ifndef WINLAND_DESKTOP_WINDOW_MANAGER_H_
#define WINLAND_DESKTOP_WINDOW_MANAGER_H_

#include "desktop/app_icons.h"
#include "draw/controls/control.h"
#include "draw/controls/input.h"
#include "draw/text/font.h"

#include <memory>
#include <utility>
#include <vector>

struct WlrToplevel;

namespace NC::Winland::Backend {
class Backend;
namespace Shell {
class Toplevel;
}
} // namespace NC::Winland::Backend

namespace NC::Winland::Draw::Controls {
class Frame;
class IconView;
} // namespace NC::Winland::Draw::Controls

namespace NC::Winland::Desktop {

class ClientWindow;

// Owns the clients' windows and routes input between the compositor's own
// controls and the clients.
//
// The pointer belongs to either a control or a client surface. Input goes
// through the control tree as usual; when it lands on a ClientView, that
// hands it to the client. If pointer motion ends anywhere else, the client
// that had the pointer loses it.
class WindowManager {
public:
  // `root` holds the windows; `input` turns backend events into Input.
  // `icons` is the desktop: it gets an icon for each minimized window,
  // the client's own or from `app_icons`.
  WindowManager(Backend::Backend &backend, Draw::Controls::Control &root,
                Draw::Controls::InputTracker &input,
                Draw::Controls::IconView &icons, AppIcons app_icons,
                std::shared_ptr<Draw::Text::Font> font);
  WindowManager(const WindowManager &) = delete;
  WindowManager &operator=(const WindowManager &) = delete;
  ~WindowManager();

  // A client made a window (BackendEventType::kNewToplevel).
  void AddToplevel(std::unique_ptr<Backend::Shell::Toplevel> toplevel);

  // For the windows made from now on.
  void SetFont(std::shared_ptr<Draw::Text::Font> font) {
    font_ = std::move(font);
  }

  // Dispatches pointer input through the control tree. Returns whether a
  // control handled it.
  bool DispatchPointer(const Draw::Controls::Input &input);

  // Frees the windows of clients that closed them. Call regularly from
  // outside their callbacks, e.g. once per output frame.
  void Update();

  // ---- Minimizing ----------------------------------------------------------
  //
  // For any top-level frame, a client's or not.

  // Hides the frame and puts an icon for it on the desktop; a double click
  // on that brings the frame back, a right click opens its system menu. The
  // next window becomes active. Does nothing if the frame is hidden already.
  void Minimize(Draw::Controls::Frame &frame);
  // Shows and activates a minimized frame, and takes its icon away. Does
  // nothing to a frame that isn't minimized.
  void Unminimize(Draw::Controls::Frame &frame);
  // Takes the frame's icon away, if it has one, leaving the frame hidden.
  // Must be called before a frame that may be minimized is destroyed.
  void RemoveIcon(Draw::Controls::Frame &frame);
  // Hides a frame for good, minimized or not, e.g. when it is closed. If it was
  // active, the next window becomes active.
  void Hide(Draw::Controls::Frame &frame);
  // Call when the frame's text changed, to relabel its icon if it has one.
  void UpdateIconLabel(Draw::Controls::Frame &frame);
  // The same when GetIconFor the frame changed.
  void UpdateIcon(Draw::Controls::Frame &frame);

  // ---- Switching (TaskSwitcher) --------------------------------------------

  // The windows the user can go to: those that show, topmost first, then the
  // minimized ones. Not those behind a modal one, which stands for them.
  std::vector<Draw::Controls::Frame *> GetFrames() const;
  // Activates one of them, restoring it if it is minimized.
  void Show(Draw::Controls::Frame &frame);
  // Leaves no frame active, and so no client with the keyboard.
  void DeactivateFrames();
  // The icon the client gave the window, or else the one we have for the
  // application; the fallback if there is none, or it isn't a client's.
  const AppIcons::Icon &GetIconFor(const Draw::Controls::Frame &frame) const;

  // ---- For ClientWindow / ClientView ---------------------------------------

  Draw::Controls::Control &GetRoot() { return root_; }
  Draw::Controls::Point GetCursor() const { return input_.GetCursor(); }
  // A client took the pointer during the current dispatch.
  void NotePointerOnClient() { pointer_on_client_ = true; }
  // The frame around a client's window; null if there is none.
  Draw::Controls::Frame *FindFrame(const WlrToplevel *toplevel) const;
  // Where the next new window goes: cascading from the top-left.
  Draw::Controls::Point NextWindowPosition();

private:
  // Opens the system menu of a minimized frame, for its icon.
  void OpenIconMenu(Draw::Controls::Frame &frame, Draw::Controls::Point cursor);

  // Gives the pointer the look the controls want, or an arrow if it just
  // moved onto a client, which then sets its own.
  void UpdatePointerShape(Draw::Controls::Point cursor, bool was_on_client);

  // Activates the topmost visible frame, if no frame is active.
  void ActivateSomeFrame();

  Backend::Backend &backend_;
  Draw::Controls::Control &root_;
  Draw::Controls::InputTracker &input_;
  Draw::Controls::IconView &icons_;
  AppIcons app_icons_;
  std::shared_ptr<Draw::Text::Font> font_;

  std::vector<std::unique_ptr<ClientWindow>> windows_;

  bool pointer_on_client_ = false;
  int cascade_ = 0;
};

} // namespace NC::Winland::Desktop

#endif
