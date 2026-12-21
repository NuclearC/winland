#ifndef WINLAND_APP_TIMER_H_
#define WINLAND_APP_TIMER_H_

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <utility>

namespace NC::Winland::App {

// Calls something again and again while Application::Run runs, e.g. to move the
// hands of a clock:
//
//   Timer timer(std::bind_front(&Clock::ShowTime, &clock));
//   timer.Start(1000);
//
// The callback may use the controls, and stop or restart the timer, but not
// destroy it. For something that happens once, stop it there.
//
// Only for the main thread.
class Timer {
public:
  explicit Timer(std::function<void()> on_tick)
      : on_tick_(std::move(on_tick)) {}
  Timer(const Timer &) = delete;
  Timer &operator=(const Timer &) = delete;
  ~Timer() { Stop(); }

  // Ticks every `interval_msec` from now on, the first time after that long.
  // Starts over if it is running.
  void Start(std::uint32_t interval_msec);
  // No tick comes after this.
  void Stop();
  bool IsRunning() const { return sdl_timer_ != 0; }

  // For Application: handles a kTimerEvent.
  static void HandleEvent(const SDL_Event &event);

private:
  std::function<void()> on_tick_;
  SDL_TimerID sdl_timer_ = 0;
  std::int32_t id_ = 0; // another one each time it starts
};

} // namespace NC::Winland::App

#endif
