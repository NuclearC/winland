#ifndef WINLAND_APP_POINTER_H_
#define WINLAND_APP_POINTER_H_

#include "draw/pointer_shape.h"

#include <SDL3/SDL.h>

#include <map>
#include <optional>

namespace NC::Winland::App {

// Sets what the mouse pointer looks like over our windows. One for all of them,
// as SDL has only one cursor.
class Pointer {
public:
  Pointer() = default;
  Pointer(const Pointer &) = delete;
  Pointer &operator=(const Pointer &) = delete;
  // Before SDL_Quit.
  ~Pointer();

  // Cheap to call repeatedly with the same shape.
  void Show(Draw::PointerShape shape);

private:
  std::optional<Draw::PointerShape> shown_;
  // Made when first shown. Null if that failed.
  std::map<Draw::PointerShape, SDL_Cursor *> cursors_;
};

} // namespace NC::Winland::App

#endif
