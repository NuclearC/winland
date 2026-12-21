#include "app/pointer.h"

namespace NC::Winland::App {

using Draw::PointerShape;

namespace {

SDL_SystemCursor ToSystemCursor(PointerShape shape) {
  switch (shape) {
  case PointerShape::kArrow:
    return SDL_SYSTEM_CURSOR_DEFAULT;
  case PointerShape::kResizeHorizontal:
    return SDL_SYSTEM_CURSOR_EW_RESIZE;
  case PointerShape::kResizeVertical:
    return SDL_SYSTEM_CURSOR_NS_RESIZE;
  case PointerShape::kResizeNwse:
    return SDL_SYSTEM_CURSOR_NWSE_RESIZE;
  case PointerShape::kResizeNesw:
    return SDL_SYSTEM_CURSOR_NESW_RESIZE;
  case PointerShape::kText:
    return SDL_SYSTEM_CURSOR_TEXT;
  }
  return SDL_SYSTEM_CURSOR_DEFAULT;
}

} // namespace

Pointer::~Pointer() {
  for (const auto &[shape, cursor] : cursors_) {
    SDL_DestroyCursor(cursor);
  }
}

void Pointer::Show(PointerShape shape) {
  if (shown_ == shape) {
    return;
  }
  shown_ = shape;

  const auto [it, is_new] = cursors_.try_emplace(shape, nullptr);
  if (is_new) {
    it->second = SDL_CreateSystemCursor(ToSystemCursor(shape));
    if (!it->second) {
      SDL_Log("SDL_CreateSystemCursor failed: %s", SDL_GetError());
    }
  }
  SDL_SetCursor(it->second ? it->second : SDL_GetDefaultCursor());
}

} // namespace NC::Winland::App
