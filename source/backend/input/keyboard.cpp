
#include "keyboard.h"

#include "backend/wlr/wlrkeyboard.h"

namespace NC::Winland::Backend::Input {

Keyboard::Keyboard(WlrKeyboard *handle)
    : Device(WlrKeyboardGetName(handle),
             static_cast<size_t>(KeyboardEventType::NUM_EVENTS)),
      handle_(handle) {
  const WlrKeyboardListener listener{
      .user_data = this,
      .key = &Keyboard::OnKey,
      .destroy = &Keyboard::OnDestroy,
  };
  WlrKeyboardSetListener(handle_, &listener);
}

Keyboard::~Keyboard() {
  if (handle_)
    WlrKeyboardSetListener(handle_, nullptr);
}

DeviceType Keyboard::GetType() const { return DeviceType::kKeyboard; }

bool Keyboard::IsConnected() const { return handle_ != nullptr; }

int Keyboard::OnKey(void *user_data, const WlrKeyboardKeyArgs *args) {
  auto *self = static_cast<Keyboard *>(user_data);
  Event::Args event;
  event.key = {.time_msec = args->time_msec,
               .keycode = args->keycode,
               .keysym = args->keysym,
               .modifiers = args->modifiers,
               .pressed = args->pressed != 0};
  return self->Notify(KeyboardEventType::kKey, std::move(event));
}

void Keyboard::OnDestroy(void *user_data) {
  auto *self = static_cast<Keyboard *>(user_data);
  self->handle_ = nullptr;
  self->Notify(DeviceEventType::kDestroy, Event::Args{});
}

} // namespace NC::Winland::Backend::Input
