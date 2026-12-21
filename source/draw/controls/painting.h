#ifndef WINLAND_DRAW_CONTROLS_PAINTING_H_
#define WINLAND_DRAW_CONTROLS_PAINTING_H_

#include "draw/buffer.h"
#include "draw/canvas.h"

// Shapes that several controls draw.
namespace NC::Winland::Draw::Controls {

enum class Bevel { kRaised, kSunken };

// Draws a button without its label, filling `bounds`: black outline, then a
// face with a bevel. Raised: a 1px light line top-left and a 2px dark shadow
// bottom-right. Sunken: just a 1px dark line top-left. `bounds` should be at
// least 4 pixels each way.
void DrawButtonBox(Canvas &cv, Rectangle const &bounds, Bevel bevel);

// The same for a push button: the outline is 1px thick, or 2px if the button is
// `focused`, without its corner pixels, so it looks rounded; what is behind
// shows there. Raised, the light side is 2px thick too. `bounds` should be at
// least 8 pixels each way.
void DrawPushButtonBox(Canvas &cv, Rectangle const &bounds, Bevel bevel,
                       bool focused);

// Fills `bounds` with the background of something to type or choose in, e.g. an
// edit box: white, or grey when disabled. With a black line around it if
// `outlined`.
void DrawField(Canvas &cv, Rectangle const &bounds, bool enabled,
               bool outlined = true);

// Draws `picture` at its own size in the middle of `area`. Doesn't clip it to
// that.
void DrawCentered(Canvas &cv, Buffer const &picture, Rectangle const &area);

// Draws a dotted line along the inside edges of `rect`: every other pixel. It
// marks what has the keyboard focus, usually around a label.
void DrawFocusRect(Canvas &cv, Color const &color, Rectangle const &rect);

enum class ArrowDirection { kUp, kDown, kLeft, kRight };

// Draws a filled triangle, `depth` pixels from its point to its base, which is
// 2 * depth - 1 pixels long. Up and down arrows are centred on the column
// `center` and start at the row `start`; left and right arrows are centred on
// the row `center` and start at the column `start`.
void DrawArrow(Canvas &cv, Color const &color, int center, int start, int depth,
               ArrowDirection direction);

} // namespace NC::Winland::Draw::Controls

#endif
