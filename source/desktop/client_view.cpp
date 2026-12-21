#include "client_view.h"

#include "backend/shell/toplevel.h"
#include "desktop/window_manager.h"

namespace NC::Winland::Desktop {

using Draw::Controls::Input;
using Draw::Controls::InputType;

bool ClientView::OnInput(const Input &input) {
  switch (input.type) {
  case InputType::kMotion:
    if (toplevel_.PointerMotion(input.args.motion.time_msec, input.cursor.x,
                                input.cursor.y)) {
      manager_.NotePointerOnClient();
    }
    return true;

  case InputType::kButton:
    // The pointer may not have moved since the window appeared under it:
    // make sure the client has it before the press.
    if (toplevel_.PointerMotion(input.args.button.time_msec, input.cursor.x,
                                input.cursor.y)) {
      manager_.NotePointerOnClient();
    }
    // Keep getting motion while a button is held, even off the client
    // area, as the client expects (it gets the motion through the seat's
    // grab). The button itself reaches the client by the backend's default
    // handling, since the cursor handler lets it through.
    if (input.args.button.pressed) {
      CapturePointer();
    } else {
      ReleasePointer();
    }
    return true;

  case InputType::kKey:
    return false; // keys go to the client with keyboard focus anyway

  case InputType::kScroll:
    // As for a press. The backend then sends the client the scrolling itself.
    if (toplevel_.PointerMotion(input.args.scroll.time_msec, input.cursor.x,
                                input.cursor.y)) {
      manager_.NotePointerOnClient();
    }
    return true;
  }
  return false;
}

} // namespace NC::Winland::Desktop
