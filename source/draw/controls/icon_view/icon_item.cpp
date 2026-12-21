#include "icon_item.h"

#include "draw/controls/painting.h"
#include "draw/theme.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {

using namespace IconMetrics;

namespace {

Rectangle GetIconArea(CellPosition cell) {
  return MakeRect(cell.x + (kCellWidth - kIconSize) / 2, cell.y + kCellPaddingY,
                  kIconSize, kIconSize);
}

} // namespace

void IconItem::SetLabel(std::string label) {
  label_ = std::move(label);
  short_lines_.Invalidate();
  full_lines_.Invalidate();
}

const std::vector<Text::RenderedText> &IconItem::GetLines(const FontPtr &font,
                                                          bool full) const {
  return (full ? full_lines_ : short_lines_).Get(font, label_);
}

Rectangle IconItem::GetLabelBox(const FontPtr &font, CellPosition cell,
                                bool full_label) const {
  const auto &lines = GetLines(font, full_label);
  if (lines.empty()) {
    return MakeRect(cell.x, cell.y, 0, 0);
  }
  int width = 0;
  for (const auto &line : lines) {
    width = std::max(width, line.mask.GetWidth());
  }
  width += 2 * kLabelPaddingX;
  const int height = static_cast<int>(lines.size()) * font->GetLineHeight();

  const int y = cell.y + kCellPaddingY + kIconSize + kLabelGap;
  return MakeRect(cell.x + (kCellWidth - width) / 2, y, width, height);
}

bool IconItem::HitTest(const FontPtr &font, CellPosition cell,
                       bool full_label, Point p) const {
  return Contains(GetIconArea(cell), p) ||
         Contains(GetLabelBox(font, cell, full_label), p);
}

void IconItem::Draw(Canvas &cv, const FontPtr &font, CellPosition cell,
                    bool full_label, bool selected,
                    bool focused, Color const &text_color) const {
  DrawIcon(cv, cell);
  DrawLabel(cv, font, cell, full_label, selected, focused, text_color);
}

void IconItem::DrawIcon(Canvas &cv, CellPosition cell) const {
  if (!icon_) {
    return;
  }
  const Rectangle area = GetIconArea(cell);
  Canvas::ClipScope scope(cv, area); // it may be bigger than that
  DrawCentered(cv, *icon_, area);
}

void IconItem::DrawLabel(Canvas &cv, const FontPtr &font, CellPosition cell,
                         bool full_label, bool selected,
                         bool focused, Color const &text_color) const {
  const auto &lines = GetLines(font, full_label);
  if (lines.empty()) {
    return;
  }
  const Rectangle box = GetLabelBox(font, cell, full_label);
  if (selected) {
    cv.FillRect(Theme::Get().selection, box);
  }
  // Windows NT 3.51 doesn't draw this (or I dont know when it draws it)
  // if (focused) {
  //   DrawFocusRect(cv, Theme::Get().selection_text, box);
  // }
  int y = box.y;
  for (const auto &line : lines) {
    const int x = cell.x + (kCellWidth - line.mask.GetWidth()) / 2;
    cv.DrawMask(selected ? Theme::Get().selection_text : text_color, line.mask,
                static_cast<int16_t>(x), static_cast<int16_t>(y));
    y += font->GetLineHeight();
  }
}

} // namespace NC::Winland::Draw::Controls
