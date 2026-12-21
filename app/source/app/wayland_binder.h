#ifndef WINLAND_APP_WAYLAND_BINDER_H_
#define WINLAND_APP_WAYLAND_BINDER_H_

#include <cstdint>

struct wl_display;
struct wl_event_queue;
struct wl_interface;
struct wl_proxy;
struct wl_registry;

namespace NC::Winland::App {

// Gets globals of the compositor's that SDL doesn't know about, over SDL's
// connection. What it binds is on a queue of its own at first, so that waiting
// for answers doesn't handle SDL's events behind its back; Release hands it
// over to SDL, which dispatches it along with its own events from then on.
//
// Only needed while binding. Release everything before it goes.
class WaylandBinder {
public:
  WaylandBinder();
  WaylandBinder(const WaylandBinder &) = delete;
  WaylandBinder &operator=(const WaylandBinder &) = delete;
  ~WaylandBinder();

  // Null if the compositor doesn't have it, or we aren't on Wayland. `version`
  // is the highest we know.
  wl_proxy *Bind(const wl_interface &interface, std::uint32_t version);
  // Waits until the compositor has handled, and answered, everything so far.
  void Roundtrip();
  void Release(wl_proxy *proxy);

private:
  wl_display *display_ = nullptr;
  wl_event_queue *queue_ = nullptr;
};

} // namespace NC::Winland::App

#endif
