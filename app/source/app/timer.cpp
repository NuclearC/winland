#include "app/timer.h"

#include "app/events.h"

#include <map>

namespace NC::Winland::App {

namespace {

// By id. A tick may still be waiting among the events when its timer stops or
// goes away; it isn't in here any more then.
std::map<std::int32_t, Timer *> &RunningTimers() {
  static std::map<std::int32_t, Timer *> timers;
  return timers;
}

// Called by SDL on a thread of its own: leave the rest to the event loop.
Uint32 OnSdlTimer(void *id, SDL_TimerID /*timer*/, Uint32 interval) {
  SDL_Event event{};
  event.type = kTimerEvent;
  event.user.code = static_cast<Sint32>(reinterpret_cast<std::intptr_t>(id));
  SDL_PushEvent(&event);
  return interval; // until the next one
}

} // namespace

void Timer::Start(std::uint32_t interval_msec) {
  static std::int32_t last_id = 0;
  Stop();
  id_ = ++last_id;
  sdl_timer_ =
      SDL_AddTimer(interval_msec, &OnSdlTimer,
                   reinterpret_cast<void *>(static_cast<std::intptr_t>(id_)));
  if (!sdl_timer_) {
    SDL_Log("SDL_AddTimer failed: %s", SDL_GetError());
    return;
  }
  RunningTimers()[id_] = this;
}

void Timer::Stop() {
  if (sdl_timer_) {
    SDL_RemoveTimer(sdl_timer_);
    sdl_timer_ = 0;
    RunningTimers().erase(id_);
  }
}

void Timer::HandleEvent(const SDL_Event &event) {
  const auto it = RunningTimers().find(event.user.code);
  if (it != RunningTimers().end() && it->second->on_tick_) {
    it->second->on_tick_();
  }
}

} // namespace NC::Winland::App
