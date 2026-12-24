
#ifndef WINLAND_BACKEND_BACKEND_H_
#define WINLAND_BACKEND_BACKEND_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "draw/canvas.h"
#include "draw/pointer_shape.h"
#include "draw/theme.h"
#include "event/event.h"
#include "input/device.h"
#include "output/output.h"
#include "scene/window.h"
#include "shell/toplevel.h"

struct WlrServer;
struct WlrFdWatch;

namespace NC::Winland::Backend {

enum class RunResult { kSuccess = 0, kFailure };

enum class BackendEventType : size_t {
  kNewInputDevice = 0, // args.input_device
  kNewOutputDevice,    // args.output_device
  kNewToplevel,        // args.toplevel: a client created a window
  kLogOff,             // a client asks to end the session
  kDestroy,
  NUM_EVENTS
};

class Backend : public Event::Observable {

private:
  struct FdWatch {
    std::function<void()> on_readable;
    WlrFdWatch *handle = nullptr;
  };

  WlrServer *server_;
  // By pointer: the C side keeps their addresses.
  std::vector<std::unique_ptr<FdWatch>> fd_watches_;

  static void OnFdReady(void *user_data);

public:
  // `desktop_color` fills the outputs behind everything else.
  explicit Backend(Draw::Color const &desktop_color);
  Backend(const Backend &) = delete; // FUCK THIS
  ~Backend();

  RunResult Run();

  // A new, empty window in the window layer, on top of the others. Null if
  // the backend failed to start up.
  std::unique_ptr<Scene::Window> CreateWindow();

  // Makes every output send kFrame soon. Outputs don't send it all the time,
  // only when asked to or when something in the scene changed. Cheap to call
  // repeatedly.
  void ScheduleFrame();

  // The area of the output at a position on the desktop, or of the closest one
  // if there is none there. Empty without any output.
  std::optional<Draw::Rectangle> GetOutputAreaAt(int x, int y) const;

  void SetDesktopColor(Draw::Color const &color);

  // Tells our clients the colours and fonts to use, now and whenever one connects.
  void SetTheme(Draw::Theme const &theme);

  // Calls `on_readable` from Run() whenever `fd` is readable, as long as the
  // backend lives. It should read what is there, or it is called again at
  // once. The fd stays the caller's. Does nothing if it is -1.
  void WatchFd(int fd, std::function<void()> on_readable);

  // No client gets pointer input until a Toplevel::PointerMotion finds one
  // under the cursor again. Call when the pointer is over the compositor's
  // own controls.
  void ClearPointerFocus();

  // The pointer is at (x, y) in layout coordinates. If a menu, tooltip, ... of
  // an X11 client is there, gives it the pointer, sends the motion and returns
  // true. They are above every window and belong to none, so ask this before
  // looking for a control there. While a button is held, true only if one of
  // them got the press.
  bool PointerMotionOnX11Popup(std::uint32_t time_msec, double x, double y);

  // What the pointer looks like, until a client that has it sets its own
  // image. Cheap to call repeatedly.
  void SetPointerShape(Draw::PointerShape shape);

  // Makes Run() return. Safe to call from event callbacks.
  void Stop();
};

} // namespace NC::Winland::Backend

#endif
