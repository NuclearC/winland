
#include "output.h"

#include "backend/wlr/wlroutput.h"

namespace NC::Winland::Backend::Output {

Output::Output(WlrOutput *handle)
    : Event::Observable(static_cast<size_t>(OutputEventType::NUM_EVENTS)),
      handle_(handle), name_(WlrOutputGetName(handle)) {
  const WlrOutputListener listener{
      .user_data = this,
      .frame = &Output::OnFrame,
      .destroy = &Output::OnDestroy,
  };
  WlrOutputSetListener(handle_, &listener);
}

Output::~Output() {
  if (handle_)
    WlrOutputSetListener(handle_, nullptr);
}

bool Output::IsConnected() const { return handle_ != nullptr; }

const std::string &Output::GetName() const { return name_; }

int Output::GetWidth() const {
  return handle_ ? WlrOutputGetWidth(handle_) : 0;
}

int Output::GetHeight() const {
  return handle_ ? WlrOutputGetHeight(handle_) : 0;
}

int Output::GetRefresh() const {
  return handle_ ? WlrOutputGetRefresh(handle_) : 0;
}

int Output::OnFrame(void *user_data, WlrOutputFrameArgs *args) {
  auto *self = static_cast<Output *>(user_data);
  Event::Args event;
  event.frame = {.time_nsec = args->time_nsec,
                 .pixels = static_cast<std::uint8_t *>(args->pixels),
                 .width = args->width,
                 .height = args->height,
                 .stride = args->stride,
                 .fresh = args->fresh != 0,
                 .damaged = args->damaged != 0};
  // The callback gets the event by reference, so it can clear `damaged`.
  const bool render = self->Notify(OutputEventType::kFrame, std::move(event));
  args->damaged = event.frame.damaged ? 1 : 0;
  return render;
}

void Output::OnDestroy(void *user_data) {
  auto *self = static_cast<Output *>(user_data);
  self->handle_ = nullptr;
  self->Notify(OutputEventType::kDestroy, Event::Args{});
}

} // namespace NC::Winland::Backend::Output
