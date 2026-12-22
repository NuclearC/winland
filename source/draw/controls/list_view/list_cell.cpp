#include "list_cell.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {

// ---- ListCell --------------------------------------------------------------

const std::string &ListCell::GetText() const {
  static const std::string empty;
  return empty;
}

int ListCell::GetHeight(const FontPtr &font) const {
  return font ? font->GetLineHeight() : 0;
}

// ---- TextCell --------------------------------------------------------------

int TextCell::GetTextWidth(const FontPtr &font) const {
  return font ? font->MeasureWidth(text_) : 0;
}

int TextCell::GetWidth(const FontPtr &font) const {
  return GetTextWidth(font);
}

void TextCell::DrawText(CellPaint const &paint, int x) const {
  const auto *text = rendered_.Get(paint.font, text_);
  if (!text) {
    return;
  }
  const int y =
      paint.bounds.y + (paint.bounds.height - paint.font->GetLineHeight()) / 2;
  paint.cv.DrawMask(paint.text_color, text->mask,
                    static_cast<int16_t>(x - text->origin_x),
                    static_cast<int16_t>(y));
}

void TextCell::Draw(CellPaint const &paint) const {
  const int x = paint.align == CellAlign::kRight
                    ? paint.bounds.x + paint.bounds.width -
                          GetTextWidth(paint.font)
                    : paint.bounds.x;
  DrawText(paint, x);
}

// ---- IconTextCell ----------------------------------------------------------

int IconTextCell::GetWidth(const FontPtr &font) const {
  const int text = GetTextWidth(font);
  const int icon = GetIconWidth();
  return icon && text ? icon + kGap + text : icon + text;
}

int IconTextCell::GetHeight(const FontPtr &font) const {
  return std::max(TextCell::GetHeight(font), icon_ ? icon_->GetHeight() : 0);
}

void IconTextCell::Draw(CellPaint const &paint) const {
  const Rectangle &bounds = paint.bounds;
  int x = paint.align == CellAlign::kRight
              ? bounds.x + bounds.width - GetWidth(paint.font)
              : bounds.x;
  if (icon_) {
    const int y = bounds.y + (bounds.height - icon_->GetHeight()) / 2;
    paint.cv.DrawBuffer(*icon_, static_cast<int16_t>(x),
                        static_cast<int16_t>(y));
    x += GetIconWidth() + kGap;
  }
  DrawText(paint, x);
}

// ---- Rows ------------------------------------------------------------------

ListRow MakeTextRow(std::vector<std::string> texts) {
  ListRow row;
  row.reserve(texts.size());
  for (std::string &text : texts) {
    row.push_back(MakeTextCell(std::move(text)));
  }
  return row;
}

} // namespace NC::Winland::Draw::Controls
