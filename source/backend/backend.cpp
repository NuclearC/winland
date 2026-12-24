

#include "backend.h"
#include "event/event.h"
#include "input/cursor.h"
#include "input/keyboard.h"
#include "output/output.h"

#include "wlr/wlrbackend.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

namespace NC::Winland::Backend {

namespace {

// A colour channel -> 0 to 1.
float ToFloat(std::uint16_t channel) {
  return static_cast<float>(channel) / 65535.0f;
}

// Opaque RGBA, as the C side wants it.
std::array<float, 4> ToFloats(Draw::Color const &color) {
  return {ToFloat(color.red), ToFloat(color.green), ToFloat(color.blue), 1.0f};
}

// The C side owns the device; the wrapper detaches itself when destroyed, so
// it is fine if no one takes ownership of it.
void OnPointerAdded(void *user_data, WlrPointer *pointer) {
  Event::Args args;
  args.input_device = std::make_unique<Input::Cursor>(pointer);
  static_cast<Backend *>(user_data)->Notify(BackendEventType::kNewInputDevice,
                                            std::move(args));
}

void OnKeyboardAdded(void *user_data, WlrKeyboard *keyboard) {
  Event::Args args;
  args.input_device = std::make_unique<Input::Keyboard>(keyboard);
  static_cast<Backend *>(user_data)->Notify(BackendEventType::kNewInputDevice,
                                            std::move(args));
}

void OnToplevelAdded(void *user_data, WlrToplevel *toplevel) {
  Event::Args args;
  args.toplevel = std::make_unique<Shell::Toplevel>(toplevel);
  static_cast<Backend *>(user_data)->Notify(BackendEventType::kNewToplevel,
                                            std::move(args));
}

void OnLogOff(void *user_data) {
  static_cast<Backend *>(user_data)->Notify(BackendEventType::kLogOff,
                                            Event::Args{});
}

void OnOutputAdded(void *user_data, WlrOutput *output) {
  Event::Args args;
  args.output_device = std::make_unique<Output::Output>(output);
  static_cast<Backend *>(user_data)->Notify(BackendEventType::kNewOutputDevice,
                                            std::move(args));
}

WlrPointerShape ToWlrShape(Draw::PointerShape shape) {
  switch (shape) {
  case Draw::PointerShape::kArrow:
    return WLR_POINTER_SHAPE_ARROW;
  case Draw::PointerShape::kResizeHorizontal:
    return WLR_POINTER_SHAPE_RESIZE_EW;
  case Draw::PointerShape::kResizeVertical:
    return WLR_POINTER_SHAPE_RESIZE_NS;
  case Draw::PointerShape::kResizeNwse:
    return WLR_POINTER_SHAPE_RESIZE_NWSE;
  case Draw::PointerShape::kResizeNesw:
    return WLR_POINTER_SHAPE_RESIZE_NESW;
  case Draw::PointerShape::kText:
    return WLR_POINTER_SHAPE_TEXT;
  }
  return WLR_POINTER_SHAPE_ARROW;
}

} // namespace

Backend::Backend(Draw::Color const &desktop_color)
    : Event::Observable(static_cast<size_t>(BackendEventType::NUM_EVENTS)) {

  const auto background = ToFloats(desktop_color);
  const WlrCreateInfo create_info{
      .user_data = this,
      .pointer_added = &OnPointerAdded,
      .keyboard_added = &OnKeyboardAdded,
      .output_added = &OnOutputAdded,
      .toplevel_added = &OnToplevelAdded,
      .log_off = &OnLogOff,
      .background_color = {background[0], background[1], background[2],
                           background[3]},
  };

  server_ = WlrCreate(&create_info);
}

Backend::~Backend() {
  for (const auto &watch : fd_watches_) {
    WlrUnwatchFd(watch->handle);
  }
  WlrDestroy(server_);
}

RunResult Backend::Run() {
  if (!server_ || !WlrRun(server_))
    return RunResult::kFailure;
  return RunResult::kSuccess;
}

std::unique_ptr<Scene::Window> Backend::CreateWindow() {
  WlrWindow *handle = WlrWindowCreate(server_);
  if (!handle)
    return nullptr;
  return std::make_unique<Scene::Window>(handle);
}

void Backend::ScheduleFrame() { WlrScheduleFrame(server_); }

std::optional<Draw::Rectangle> Backend::GetOutputAreaAt(int x, int y) const {
  WlrOutputArea area;
  if (!WlrGetOutputAreaAt(server_, x, y, &area)) {
    return std::nullopt;
  }
  return Draw::Rectangle{static_cast<std::int16_t>(area.x),
                         static_cast<std::int16_t>(area.y),
                         static_cast<std::uint16_t>(area.width),
                         static_cast<std::uint16_t>(area.height)};
}

void Backend::SetDesktopColor(Draw::Color const &color) {
  WlrSetBackgroundColor(server_, ToFloats(color).data());
}

void Backend::SetTheme(Draw::Theme const &theme) {
  std::vector<WlrThemeColor> colors;
  for (const auto &[name, color] : theme.GetColors()) {
    const std::uint32_t rgb = (color.red >> 8) << 16 |
                              (color.green >> 8) << 8 | color.blue >> 8;
    colors.push_back({name.data(), rgb});
  }
  auto named_fonts = theme.GetFonts(); // holds the strings
  std::vector<WlrThemeFont> fonts;
  for (auto &[name, path] : named_fonts) {
    // Clients may run in another directory.
    std::error_code error;
    if (auto full = std::filesystem::absolute(path, error); !error) {
      path = full.lexically_normal().string();
    }
    fonts.push_back({name.data(), path.c_str()});
  }
  std::vector<WlrThemeOption> options;
  for (const auto &[name, enabled] : theme.GetOptions()) {
    options.push_back({name.data(), enabled});
  }
  WlrSetTheme(server_, colors.data(), colors.size(), fonts.data(),
              fonts.size(), options.data(), options.size());
}

void Backend::WatchFd(int fd, std::function<void()> on_readable) {
  auto watch = std::make_unique<FdWatch>(std::move(on_readable));
  watch->handle = WlrWatchFd(server_, fd, &Backend::OnFdReady, watch.get());
  if (watch->handle) {
    fd_watches_.push_back(std::move(watch));
  }
}

void Backend::OnFdReady(void *user_data) {
  static_cast<FdWatch *>(user_data)->on_readable();
}

void Backend::ClearPointerFocus() { WlrSeatClearPointerFocus(server_); }

bool Backend::PointerMotionOnX11Popup(std::uint32_t time_msec, double x,
                                      double y) {
  return WlrX11PopupPointerMotion(server_, time_msec, x, y);
}

void Backend::SetPointerShape(Draw::PointerShape shape) {
  WlrSetPointerShape(server_, ToWlrShape(shape));
}

void Backend::Stop() {
  if (server_)
    WlrStop(server_);
}

} // namespace NC::Winland::Backend
