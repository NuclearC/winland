#ifndef WINLAND_DRAW_CONTROLS_ICON_VIEW_ICON_METRICS_H_
#define WINLAND_DRAW_CONTROLS_ICON_VIEW_ICON_METRICS_H_

// Sizes (pixels) of an icon view's cells and what is in them.
namespace NC::Winland::Draw::Controls::IconMetrics {

inline constexpr int kIconSize = 32;
inline constexpr int kMaxLabelLines = 2;

inline constexpr int kCellWidth = 80;
inline constexpr int kCellPaddingY = 6;  // above the icon, below the label
inline constexpr int kLabelGap = 3;      // between the icon and the label
inline constexpr int kLabelPaddingX = 2; // in the label's box, beside the text
inline constexpr int kLabelMargin =
    2; // between the boxes of neighbours, halved

inline constexpr int kMaxTextWidth =
    kCellWidth - 2 * (kLabelPaddingX + kLabelMargin);

// The height of every cell, whatever its label.
constexpr int GetCellHeight(int line_height) {
  return 2 * kCellPaddingY + kIconSize + kLabelGap +
         kMaxLabelLines * line_height;
}

} // namespace NC::Winland::Draw::Controls::IconMetrics

#endif
