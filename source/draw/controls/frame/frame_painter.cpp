#include "frame_painter.h"

#include "draw/controls/frame/frame_metrics.h"
#include "draw/theme.h"

#include <iterator>

namespace NC::Winland::Draw::Controls {
namespace {

// Thickness of the band between the two lines of the sizing border.
constexpr int kBand = FrameMetrics::kBorderWidth - 2;

} // namespace

Color const &FramePainter::GetCaptionColor() const {
  return active_ ? Theme::Get().active_caption : Theme::Get().inactive_caption;
}

Color const &FramePainter::GetCaptionTextColor() const {
  return active_ ? Theme::Get().active_caption_text
                 : Theme::Get().inactive_caption_text;
}

void FramePainter::Draw(Canvas &cv, Rectangle const &bounds) const {
  const FrameMetrics metrics(flags_, Size{bounds.width, bounds.height},
                             maximized_);
  if (metrics.HasThickBorder()) {
    DrawThickBorder(cv, bounds, metrics.GetTopInset(),
                    metrics.GetSideInset());
  } else if (!maximized_) {
    cv.StrokeRect(Theme::Get().line, bounds);
  }
  DrawContent(cv, Offset(metrics.GetInside(), TopLeft(bounds)));
}

void FramePainter::DrawThickBorder(Canvas &cv, Rectangle const &bounds,
                                   int top, int side) const {
  const bool resizable = flags_.HasAny(FrameFlag::kResizable);
  const bool modal = flags_.HasAny(FrameFlag::kModal);

  // Modal frames tint the band with the caption color.
  const Color &band_color = modal ? GetCaptionColor() : Theme::Get().face;
  // Only resizable frames draw the inner line in black; otherwise it takes
  // the client color.
  const Color &inner_line_color =
      resizable ? Theme::Get().line : Theme::Get().window;

  const int x = bounds.x, y = bounds.y;
  const int w = bounds.width, h = bounds.height;
  // The bands are what is between the two lines.
  const int top_band = top - 2, side_band = side - 2;
  const int band_far_x = x + w - 1 - side_band; // left edge of the right band
  const int band_far_y = y + h - 1 - side_band; // top edge of the bottom band
  const int band_side_y = y + 1 + top_band;     // of the left/right bands
  const int band_side_h = h - 2 - top_band - side_band;

  // 1. The band between the two lines.
  const Rectangle band_rects[] = {
      MakeRect(x + 1, y + 1, w - 2, top_band),                   // top
      MakeRect(x + 1, band_far_y, w - 2, side_band),             // bottom
      MakeRect(x + 1, band_side_y, side_band, band_side_h),      // left
      MakeRect(band_far_x, band_side_y, side_band, band_side_h), // right
  };
  cv.FillRects(band_color, band_rects, std::size(band_rects));

  // 2. Outer and inner lines.
  cv.StrokeRect(Theme::Get().line, bounds);
  cv.StrokeRect(inner_line_color,
                MakeRect(x + side - 1, y + top - 1, w - 2 * (side - 1),
                         h - (top - 1) - (side - 1)));

  // 3. Over the band.
  if (resizable) {
    DrawNotches(cv, bounds);
  }
}

void FramePainter::DrawNotches(Canvas &cv, Rectangle const &bounds) const {
  constexpr int kCorner = FrameMetrics::kCornerSize;
  const int x = bounds.x, y = bounds.y;
  const int w = bounds.width, h = bounds.height;
  const int band_far_x = x + w - 1 - kBand;
  const int band_far_y = y + h - 1 - kBand;

  const int near_x = x + kCorner - 1;
  const int near_y = y + kCorner - 1;
  const int far_x = x + w - kCorner;
  const int far_y = y + h - kCorner;
  const Rectangle notches[] = {
      // across the top and bottom bands
      MakeRect(near_x, y + 1, 1, kBand),
      MakeRect(far_x, y + 1, 1, kBand),
      MakeRect(near_x, band_far_y, 1, kBand),
      MakeRect(far_x, band_far_y, 1, kBand),
      // across the left and right bands
      MakeRect(x + 1, near_y, kBand, 1),
      MakeRect(band_far_x, near_y, kBand, 1),
      MakeRect(x + 1, far_y, kBand, 1),
      MakeRect(band_far_x, far_y, kBand, 1),
  };
  cv.FillRects(Theme::Get().line, notches, std::size(notches));
}

void FramePainter::DrawContent(Canvas &cv, Rectangle const &area) const {
  const int separator_y = area.y + FrameMetrics::kCaptionHeight;
  const int client_y = separator_y + 1;
  const int client_h = area.y + area.height - client_y;

  cv.FillRect(GetCaptionColor(), MakeRect(area.x, area.y, area.width,
                                          FrameMetrics::kCaptionHeight));
  cv.FillRect(Theme::Get().line, MakeRect(area.x, separator_y, area.width, 1));
  cv.FillRect(Theme::Get().window,
              MakeRect(area.x, client_y, area.width, client_h));
}

} // namespace NC::Winland::Draw::Controls
