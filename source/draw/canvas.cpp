
#include "canvas.h"
#include "buffer.h"

#include <algorithm>

#include <pixman.h>

namespace NC::Winland::Draw {
Canvas::Canvas(uint8_t *pixels, int width, int height, int stride)
    : pixels_(pixels), width_(width), height_(height), stride_(stride),
      clip_{0, 0, width, height} {
  px_ = pixman_image_create_bits(PIXMAN_a8r8g8b8, width, height,
                                 reinterpret_cast<uint32_t *>(pixels), stride);
}
Canvas::~Canvas() {
  if (px_) {
    pixman_image_unref(px_);
  }
}

// ---- Clipping --------------------------------------------------------------

Rectangle Canvas::GetClip() const {
  const auto x = static_cast<int16_t>(clip_.x0 + ox_);
  const auto y = static_cast<int16_t>(clip_.y0 + oy_);
  if (IsClipEmpty()) {
    return Rectangle{x, y, 0, 0};
  }
  return Rectangle{x, y,
                   static_cast<uint16_t>(clip_.x1 - clip_.x0),
                   static_cast<uint16_t>(clip_.y1 - clip_.y0)};
}

void Canvas::SetClip(Rectangle const &rect) {
  ResetClip();
  IntersectClip(rect);
}

void Canvas::IntersectClip(Rectangle const &rect) {
  const int x = rect.x - ox_, y = rect.y - oy_;
  clip_.x0 = std::max(clip_.x0, x);
  clip_.y0 = std::max(clip_.y0, y);
  clip_.x1 = std::min(clip_.x1, x + rect.width);
  clip_.y1 = std::min(clip_.y1, y + rect.height);
}

void Canvas::ResetClip() { clip_ = {0, 0, width_, height_}; }

// ---- Origin ----------------------------------------------------------------

void Canvas::SetOrigin(int x, int y) {
  // The clip stays on the same pixels.
  ox_ = x;
  oy_ = y;
}

// ---- Drawing ---------------------------------------------------------------

void Canvas::Clear(Color const &color) {
  if (!px_ || IsClipEmpty()) {
    return;
  }
  // SRC replaces the pixels, so a transparent colour really clears them.
  const Rectangle box{static_cast<int16_t>(clip_.x0),
                      static_cast<int16_t>(clip_.y0),
                      static_cast<uint16_t>(clip_.x1 - clip_.x0),
                      static_cast<uint16_t>(clip_.y1 - clip_.y0)};
  pixman_image_fill_rectangles(PIXMAN_OP_SRC, px_, &color, 1, &box);
}

void Canvas::FillRects(Color const &color, Rectangle const *rectangles,
                       int count) {
  if (!px_ || IsClipEmpty()) {
    return;
  }
  // pixman doesn't clip solid fills to the image (an opaque OVER becomes a
  // raw fill), so a rectangle reaching past an edge would write outside the
  // pixels. Clip here, to the clip (which is inside the canvas), in batches
  // to avoid allocating.
  constexpr int kBatch = 16;
  Rectangle clipped[kBatch];
  int n = 0;

  for (int i = 0; i < count; ++i) {
    const Rectangle &r = rectangles[i];
    const int rx = r.x - ox_, ry = r.y - oy_;
    const int x0 = std::max(rx, clip_.x0);
    const int y0 = std::max(ry, clip_.y0);
    const int x1 = std::min(rx + r.width, clip_.x1);
    const int y1 = std::min(ry + r.height, clip_.y1);
    if (x1 <= x0 || y1 <= y0) {
      continue;
    }
    clipped[n++] = Rectangle{static_cast<int16_t>(x0), static_cast<int16_t>(y0),
                             static_cast<uint16_t>(x1 - x0),
                             static_cast<uint16_t>(y1 - y0)};
    if (n == kBatch) {
      pixman_image_fill_rectangles(PIXMAN_OP_OVER, px_, &color, n, clipped);
      n = 0;
    }
  }
  if (n > 0) {
    pixman_image_fill_rectangles(PIXMAN_OP_OVER, px_, &color, n, clipped);
  }
}
void Canvas::Composite(pixman_image_t *src, pixman_image_t *mask, int width,
                       int height, int x, int y, int src_x, int src_y) {
  if (!px_ || !src || width <= 0 || height <= 0) {
    return;
  }
  x -= ox_;
  y -= oy_;
  // Cut the destination rectangle down to the clip, moving the source
  // origin by as much as the destination's.
  const int x0 = std::max(x, clip_.x0);
  const int y0 = std::max(y, clip_.y0);
  const int x1 = std::min(x + width, clip_.x1);
  const int y1 = std::min(y + height, clip_.y1);
  if (x1 <= x0 || y1 <= y0) {
    return;
  }
  src_x += x0 - x;
  src_y += y0 - y;
  pixman_image_composite32(PIXMAN_OP_OVER, src, mask, px_, src_x, src_y, src_x,
                           src_y, x0, y0, x1 - x0, y1 - y0);
}

void Canvas::DrawBuffer(Buffer const &buffer, int16_t x, int16_t y) {
  Composite(buffer.GetImage(), nullptr, buffer.GetWidth(), buffer.GetHeight(),
            x, y);
}

void Canvas::DrawMask(Color const &color, Buffer const &mask, int16_t x,
                      int16_t y) {
  if (mask.IsEmpty()) {
    return;
  }
  pixman_image_t *fill = pixman_image_create_solid_fill(&color);
  Composite(fill, mask.GetImage(), mask.GetWidth(), mask.GetHeight(), x, y);
  pixman_image_unref(fill);
}

void Canvas::DrawMask(Color const &color, Buffer const &mask, int16_t x,
                      int16_t y, Rectangle const &clip) {
  ClipScope scope(*this, clip);
  DrawMask(color, mask, x, y);
}

void Canvas::DrawCanvas(Canvas const &other, int16_t x, int16_t y) {
  Composite(other.px_, nullptr, other.width_, other.height_, x, y);
}

void Canvas::StrokeRect(Color const &color, Rectangle const &rect) {
  if (rect.width == 0 || rect.height == 0) {
    return;
  }

  int count = 0;
  Rectangle rects[4];

  rects[count++] = Rectangle{
      .x = rect.x,
      .y = rect.y,
      .width = rect.width,
      .height = 1,
  };

  if (rect.height >= 2) {
    rects[count++] = Rectangle{
        .x = rect.x,
        .y = static_cast<int16_t>(rect.y + rect.height - 1),
        .width = rect.width,
        .height = 1,
    };
  }

  if (rect.height > 2) {
    const uint16_t inner_h = static_cast<uint16_t>(rect.height - 2);
    const int16_t inner_y = static_cast<int16_t>(rect.y + 1);

    rects[count++] = Rectangle{
        .x = rect.x,
        .y = inner_y,
        .width = 1,
        .height = inner_h,
    };

    if (rect.width >= 2) {
      rects[count++] = Rectangle{
          .x = static_cast<int16_t>(rect.x + rect.width - 1),
          .y = inner_y,
          .width = 1,
          .height = inner_h,
      };
    }
  }

  FillRects(color, rects, count);
}
} // namespace NC::Winland::Draw
