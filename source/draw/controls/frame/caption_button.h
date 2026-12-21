#ifndef WINLAND_DRAW_CONTROLS_FRAME_CAPTION_BUTTON_H_
#define WINLAND_DRAW_CONTROLS_FRAME_CAPTION_BUTTON_H_

#include "draw/controls/button.h"

namespace NC::Winland::Draw::Controls {

// A minimize / maximize / restore button on a frame's caption: a Button with
// an arrow for a label.
class CaptionButton : public Button {
public:
  enum class Glyph {
    kMinimize, // down arrow
    kMaximize, // up arrow
    kRestore,  // both
  };

  explicit CaptionButton(Glyph glyph) : Button(Style::kPart), glyph_(glyph) {}

  void SetGlyph(Glyph glyph);

protected:
  void DrawLabel(Canvas &cv, Color const &color,
                 Rectangle const &area) override;

private:
  Glyph glyph_;
};

} // namespace NC::Winland::Draw::Controls

#endif
