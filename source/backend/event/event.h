
#ifndef WINLAND_BACKEND_EVENT_EVENT_H_
#define WINLAND_BACKEND_EVENT_EVENT_H_

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <vector>

namespace NC::Winland::Backend::Input {
class Device;
} // namespace NC::Winland::Backend::Input

namespace NC::Winland::Backend::Output {
class Output;
} // namespace NC::Winland::Backend::Output

namespace NC::Winland::Backend::Shell {
class Toplevel;
} // namespace NC::Winland::Backend::Shell

namespace NC::Winland::Backend::Event {

// Payload of device events. Which member is valid depends on the event.
// Plain data, split out of Args so code without the backend (e.g. an app
// feeding its own input to the controls) can make one.
struct Payload {
  union {
    struct {
      std::uint32_t time_msec;
      double x, y;   // cursor position in layout coordinates, before the move
      double dx, dy; // requested movement
    } motion; // CursorEventType::kMotion

    struct {
      std::uint32_t time_msec;
      std::uint32_t button; // evdev code, e.g. BTN_LEFT
      bool pressed;
    } button; // CursorEventType::kButton

    struct {
      std::uint32_t time_msec;
      std::uint32_t keycode;   // evdev code, e.g. KEY_ESC
      std::uint32_t keysym;    // xkb keysym, e.g. XKB_KEY_Escape
      std::uint32_t modifiers; // WLR_MODIFIER_* mask
      bool pressed;
    } key; // KeyboardEventType::kKey

    struct {
      std::uint32_t time_msec;
      // Steps of the mouse wheel, or parts of one. Positive is down / right.
      double dx, dy;
    } scroll; // CursorEventType::kScroll

    struct {
      std::uint64_t time_nsec; // CLOCK_MONOTONIC

      // The output's framebuffer: premultiplied ARGB8888, native byte order
      // (= CAIRO_FORMAT_ARGB32), stride in bytes. Keeps its contents between
      // frames. nullptr if it could not be allocated.
      std::uint8_t *pixels;
      int width, height, stride;

      // In: pixels is a new, cleared buffer (first frame, or the output's
      // size changed): whatever was drawn before is gone, draw everything.
      bool fresh;
      // Out: set to false when nothing was drawn into pixels, so they are
      // not uploaded again. Starts true.
      bool damaged;
    } frame; // OutputEventType::kFrame

    struct {
      std::uint32_t edges; // Shell::ResizeEdge bits
    } resize; // ToplevelEventType::kRequestResize

    struct {
      bool maximized; // what the client asks for
    } maximize; // ToplevelEventType::kRequestMaximize
  };
};

struct Args : Payload {
  // Set by the backend's kNewInputDevice / kNewOutputDevice /
  // kNewToplevel events.
  std::unique_ptr<Input::Device> input_device;
  std::unique_ptr<Output::Output> output_device;
  std::unique_ptr<Shell::Toplevel> toplevel;

  // Defined in event.cpp, where Device and Output are complete types.
  Args();
  ~Args();
};

// For device events, returning false suppresses the backend's default
// handling of the event (e.g. moving the cursor).
using Callback = std::function<bool(Args &&)>;

template <typename EvT>
concept IsEvent = std::is_enum_v<EvT> &&
                  std::convertible_to<std::underlying_type_t<EvT>, size_t>;

class Observable {

protected:
  std::vector<Callback> event_callbacks_;

public:
  explicit Observable(std::size_t num_events);

  template <typename EvType>
    requires IsEvent<EvType>
  bool Notify(EvType event, Args &&args) {
    const size_t index = static_cast<size_t>(event);
    if (index >= event_callbacks_.size() || !event_callbacks_[index])
      return true;

    return event_callbacks_[index](std::forward<Args>(args));
  }

  template <typename EvType>
    requires IsEvent<EvType>
  void Register(EvType event, Callback callback) {
    const size_t index = static_cast<size_t>(event);
    if (index < event_callbacks_.size())
      event_callbacks_[index] = callback;
  }
};

}; // namespace NC::Winland::Backend::Event

#endif
