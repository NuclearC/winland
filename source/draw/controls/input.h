#ifndef WINLAND_DRAW_CONTROLS_INPUT_H_
#define WINLAND_DRAW_CONTROLS_INPUT_H_

#include "backend/event/event.h"
#include "draw/controls/geometry.h"
#include "draw/controls/keys.h"

namespace NC::Winland::Draw::Controls {

enum class InputType {
  kMotion, // args.motion
  kButton, // args.button
  kKey,    // args.key
  kScroll, // args.scroll; goes where the pointer is
};

// One input event as it travels through the controls: the backend's event
// payload plus what controls need to route it.
struct Input {
  InputType type;
  // The backend's payload; the union member named by `type` is valid.
  const Backend::Event::Payload &args;
  // Where the pointer is, in canvas coordinates. Set for every type (button
  // and key events don't carry a position of their own). For kMotion, the
  // position after the move.
  Point cursor;

  bool IsPointer() const { return type != InputType::kKey; }

  // Any mouse button going down / up.
  bool IsPress() const;
  bool IsRelease() const;
  // The left / right mouse button, going either way.
  bool IsLeftButton() const;
  bool IsRightButton() const;

  // A key going down (or repeating).
  bool IsKeyPress() const;
  // Which key, for kKey; Key::kOther for the rest.
  Key GetKey() const {
    return type == InputType::kKey ? ToKey(args.key.keysym) : Key::kOther;
  }
  // The character the key types, for kKey; 0 if none, and for the rest.
  char32_t GetTypedChar() const {
    return type == InputType::kKey ? Controls::GetTypedChar(args.key.keysym)
                                   : 0;
  }
  // An Alt key, going either way.
  bool IsAltKey() const;
  // A key with Ctrl, Alt or Logo held.
  bool HasShortcutModifier() const {
    return type == InputType::kKey &&
           (args.key.modifiers & KeyModifier::kShortcut);
  }
};

// Builds Inputs from backend events, keeping track of the cursor position.
// Use one per seat (i.e. one for all pointer devices).
class InputTracker {
public:
  Input Track(InputType type, const Backend::Event::Payload &args) {
    if (type == InputType::kMotion) {
      // The backend reports the position before the move. It clamps the
      // result to the outputs afterwards, so this may be a little outside;
      // the next motion event starts from the clamped position again.
      x_ = args.motion.x + args.motion.dx;
      y_ = args.motion.y + args.motion.dy;
    }
    return Input{type, args, GetCursor()};
  }

  Point GetCursor() const {
    return Point{static_cast<int16_t>(x_), static_cast<int16_t>(y_)};
  }

private:
  double x_ = 0, y_ = 0;
};

} // namespace NC::Winland::Draw::Controls

#endif
