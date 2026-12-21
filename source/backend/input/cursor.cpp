
#include "cursor.h"

#include "backend/wlr/wlrpointer.h"

namespace NC::Winland::Backend::Input {

Cursor::Cursor(WlrPointer *handle)
    : Device(WlrPointerGetName(handle),
             static_cast<size_t>(CursorEventType::NUM_EVENTS)),
      handle_(handle) {
  const WlrPointerListener listener{
      .user_data = this,
      .motion = &Cursor::OnMotion,
      .button = &Cursor::OnButton,
      .scroll = &Cursor::OnScroll,
      .destroy = &Cursor::OnDestroy,
  };
  WlrPointerSetListener(handle_, &listener);
}

Cursor::~Cursor() {
  if (handle_)
    WlrPointerSetListener(handle_, nullptr);
}

DeviceType Cursor::GetType() const { return DeviceType::kCursor; }

bool Cursor::IsConnected() const { return handle_ != nullptr; }

int Cursor::OnMotion(void *user_data, const WlrPointerMotionArgs *args) {
  auto *self = static_cast<Cursor *>(user_data);
  Event::Args event;
  event.motion = {.time_msec = args->time_msec,
                  .x = args->x,
                  .y = args->y,
                  .dx = args->dx,
                  .dy = args->dy};
  return self->Notify(CursorEventType::kMotion, std::move(event));
}

int Cursor::OnButton(void *user_data, const WlrPointerButtonArgs *args) {
  auto *self = static_cast<Cursor *>(user_data);
  Event::Args event;
  event.button = {.time_msec = args->time_msec,
                  .button = args->button,
                  .pressed = args->pressed != 0};
  return self->Notify(CursorEventType::kButton, std::move(event));
}

int Cursor::OnScroll(void *user_data, const WlrPointerScrollArgs *args) {
  auto *self = static_cast<Cursor *>(user_data);
  Event::Args event;
  event.scroll = {
      .time_msec = args->time_msec, .dx = args->dx, .dy = args->dy};
  return self->Notify(CursorEventType::kScroll, std::move(event));
}

void Cursor::OnDestroy(void *user_data) {
  auto *self = static_cast<Cursor *>(user_data);
  self->handle_ = nullptr;
  self->Notify(DeviceEventType::kDestroy, Event::Args{});
}

} // namespace NC::Winland::Backend::Input
