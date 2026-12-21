#ifndef WINLAND_APP_EVENTS_H_
#define WINLAND_APP_EVENTS_H_

#include <SDL3/SDL.h>

#include <cstdint>

namespace NC::Winland::App {

// Our own SDL events. Application reserves them, so SDL_RegisterEvents gives
// programs others.
enum : std::uint32_t {
  // The theme has changed: everything needs drawing again.
  kThemeChangedEvent = SDL_EVENT_USER,
  // For a window (event.user.windowID): the user chose an item of ours in its
  // system menu. event.user.code is which one.
  kSystemMenuEvent,
  // A Timer ticked. event.user.code is its id.
  kTimerEvent,
  kEventsEnd,
};

} // namespace NC::Winland::App

#endif
