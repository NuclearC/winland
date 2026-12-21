#ifndef WINLAND_DRAW_CONTROLS_SCROLL_ARROW_BUTTON_H_
#define WINLAND_DRAW_CONTROLS_SCROLL_ARROW_BUTTON_H_

#include "draw/controls/button.h"
#include "draw/controls/painting.h"

namespace NC::Winland::Draw::Controls {

// A Button with an arrow for a label, as at the ends of a scroll bar.
class ArrowButton : public Button {
public:
  explicit ArrowButton(ArrowDirection direction)
      : Button(Style::kPart), direction_(direction) {}

protected:
  void DrawLabel(Canvas &cv, Color const &color,
                 Rectangle const &area) override;

private:
  ArrowDirection direction_;
};

} // namespace NC::Winland::Draw::Controls

#endif
