#include "scroll_view.h"

namespace NC::Winland::Draw::Controls {

void ScrollView::SetContent(Control &content) {
  if (Control *before = GetContent(); before && before != &content) {
    before->SetParent(nullptr);
  }
  content.SetParent(this);
  Layout();
}

Control *ScrollView::GetContent() const {
  for (Control *child : GetChildren()) {
    if (!IsBar(*child)) {
      return child;
    }
  }
  return nullptr;
}

std::optional<ScrollContainer::Extent>
ScrollView::Measure(Size viewport) const {
  const Control *content = GetContent();
  if (!content) {
    return std::nullopt;
  }
  const Size size = content->GetPreferredSize(viewport);
  // Scrolled as far as it was.
  const Point position = content->GetPosition();
  return Extent{.x = {size.width, -position.x},
                .y = {size.height, -position.y}};
}

void ScrollView::OnLaidOut() {
  if (Control *content = GetContent()) {
    content->SetSize(content->GetPreferredSize(SizeOf(GetContentArea())));
    OnScrolled();
  }
}

void ScrollView::OnScrolled() {
  if (Control *content = GetContent()) {
    content->SetPosition(MakePoint(-GetHorizontalBar().GetValue(),
                                   -GetVerticalBar().GetValue()));
  }
}

} // namespace NC::Winland::Draw::Controls
