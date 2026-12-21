#include "text_control.h"

#include <utility>

namespace NC::Winland::Draw::Controls {

void TextControl::SetText(std::string text) {
  if (text == text_.GetText()) {
    return;
  }
  text_.SetText(std::move(text));
  rendered_.Invalidate();
  RequestRedraw();
  OnTextChanged();
}

void TextControl::SetTakesMnemonics(bool takes) {
  if (takes == text_.HasMarkers()) {
    return;
  }
  text_.SetHasMarkers(takes);
  rendered_.Invalidate();
  RequestRedraw();
}

void TextControl::OnShowMnemonicsChanged() {
  if (text_.HasMnemonic()) {
    RequestRedraw();
  }
}

int TextControl::MeasureText() const {
  const auto &font = GetFont();
  return font ? font->MeasureWidth(GetDisplayText()) : 0;
}

void TextControl::DrawText(Canvas &cv, Color const &color,
                           Rectangle const &area, TextAlign align) const {
  const Text::RenderedText *text = rendered_.Get(GetFont(), GetDisplayText());
  if (!text || area.width == 0 || area.height == 0) {
    return;
  }
  const int spare = static_cast<int>(area.width) - text->mask.GetWidth();
  int x = area.x;
  if (align == TextAlign::kCenter) {
    x += spare / 2;
  } else if (align == TextAlign::kRight) {
    x += spare;
  }
  const int y =
      area.y + (static_cast<int>(area.height) - text->mask.GetHeight()) / 2;

  Canvas::ClipScope scope(cv, area);
  cv.DrawMask(color, text->mask, static_cast<int16_t>(x),
              static_cast<int16_t>(y));

  // The mnemonic's underline: under its advance, one pixel below the
  // baseline.
  if (text_.HasMnemonic() && GetShowMnemonics()) {
    const Text::Font &font = *GetFont();
    const int before = font.MeasureWidth(text_.GetTextBeforeMnemonic());
    const int width = font.MeasureWidth(text_.GetMnemonicText());
    cv.FillRect(color, MakeRect(x + text->origin_x + before,
                                y + text->baseline + 1, width, 1));
  }
}

} // namespace NC::Winland::Draw::Controls
