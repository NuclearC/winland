#ifndef WINLAND_DRAW_CONTROLS_SCROLL_VIEW_H_
#define WINLAND_DRAW_CONTROLS_SCROLL_VIEW_H_

#include "draw/controls/scroll/scroll_container.h"

#include <optional>

namespace NC::Winland::Draw::Controls {

// Shows one control that may be bigger than the room there is, with scroll
// bars to reach the rest of it. They only appear when needed. The mouse wheel
// scrolls too. What is behind shows around content smaller than the view.
//
//   ScrollView scroll;
//   scroll.SetParent(&frame); // or anything else
//   scroll.SetContent(icons);
//
// The content gets the size it prefers for the room there is
// (Control::GetPreferredSize), so it can e.g. wrap to the width and only
// scroll vertically. For several controls at places of their own, use a
// ScrollArea.
class ScrollView : public ScrollContainer {
public:
  // Takes the place of the content before it, if any. Not owned; may be
  // destroyed, or moved to another parent, at any time.
  void SetContent(Control &content);
  // Null if there is none.
  Control *GetContent() const;

protected:
  std::optional<Extent> Measure(Size viewport) const override;
  void OnLaidOut() override;
  // Moves the content to where the bars say.
  void OnScrolled() override;
  void OnChildPreferredSizeChanged() override { Layout(); }
  void OnChildBoundsChanged(const Control & /*child*/) override { Layout(); }
};

} // namespace NC::Winland::Draw::Controls

#endif
