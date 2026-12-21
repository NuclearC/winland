#ifndef WINLAND_DRAW_CANVAS_H_
#define WINLAND_DRAW_CANVAS_H_

#include <cstdint>

#include <pixman.h>

namespace NC::Winland::Draw {

using Color = pixman_color_t;
using Rectangle = pixman_rectangle16_t;

static constexpr Color RGB8(uint8_t r, uint8_t g, uint8_t b) {
  return Color{(uint16_t)(r * 0x101), (uint16_t)(g * 0x101),
               (uint16_t)(b * 0x101), 0xffff};
}

class Buffer;

// THIS SHIT IS LIGHTWEIGHT AND NON-OWNING
//
// Every drawing call is clipped to the current clip rectangle, which starts
// as (and never reaches past) the whole canvas.
//
// Coordinates taken and returned (drawing, clip) are relative to the
// origin: the point drawn at pixel (0, 0). It starts at (0, 0); move it to
// draw something positioned elsewhere into a canvas of its own size.
class Canvas {

private:
  // Half-open box: [x0, x1) x [y0, y1). Empty when x1 <= x0 or y1 <= y0.
  struct Box {
    int x0, y0, x1, y1;
  };

  std::uint8_t *pixels_;
  int width_, height_, stride_;
  pixman_image_t *px_;
  Box clip_; // in pixels, not origin-relative
  int ox_ = 0, oy_ = 0;

  // Composites a width x height area of `src` (through `mask`, if any),
  // starting at (src_x, src_y) in both, with OVER at (x, y). Clipped.
  void Composite(pixman_image_t *src, pixman_image_t *mask, int width,
                 int height, int x, int y, int src_x = 0, int src_y = 0);

public:
  Canvas(uint8_t *pixels, int width, int height, int stride);
  // Owns its pixman image; copying would unref it twice.
  Canvas(const Canvas &) = delete;
  Canvas &operator=(const Canvas &) = delete;
  ~Canvas();

  int GetWidth() const { return width_; }
  int GetHeight() const { return height_; }

  // ---- Clipping ------------------------------------------------------------

  Rectangle GetClip() const;
  // True if nothing can be drawn (the clip has no area).
  bool IsClipEmpty() const {
    return clip_.x1 <= clip_.x0 || clip_.y1 <= clip_.y0;
  }
  // Replaces the clip with `rect`, limited to the canvas.
  void SetClip(Rectangle const &rect);
  // Narrows the clip to its overlap with `rect`.
  void IntersectClip(Rectangle const &rect);
  // Back to the whole canvas.
  void ResetClip();

  // Narrows the clip to `rect` for its lifetime, then puts the previous clip
  // back. Nest them to clip to a control inside its parent.
  class ClipScope {
  public:
    ClipScope(Canvas &cv, Rectangle const &rect) : cv_(cv), saved_(cv.clip_) {
      cv_.IntersectClip(rect);
    }
    ~ClipScope() { cv_.clip_ = saved_; }
    ClipScope(const ClipScope &) = delete;
    ClipScope &operator=(const ClipScope &) = delete;

  private:
    Canvas &cv_;
    Box saved_;
  };

  // ---- Origin --------------------------------------------------------------

  // Makes (x, y) the point drawn at pixel (0, 0). The clip keeps covering
  // the same pixels.
  void SetOrigin(int x, int y);
  int GetOriginX() const { return ox_; }
  int GetOriginY() const { return oy_; }

  // ---- Drawing -------------------------------------------------------------

  // Sets every pixel in the clip to `color`, replacing rather than blending
  // (so the default clears to transparent).
  void Clear(Color const &color = Color{0, 0, 0, 0});

  // Draws `buffer` with its top-left corner at (x, y), blending over what is
  // already there. A kA8 buffer draws as black; use DrawMask to colour it.
  void DrawBuffer(Buffer const &buffer, int16_t x, int16_t y);

  // Paints `color` through the alpha of `mask` (e.g. rendered text) with its
  // top-left corner at (x, y).
  void DrawMask(Color const &color, Buffer const &mask, int16_t x, int16_t y);
  // Same, but only the part of the mask inside `clip` (and the current clip)
  // is drawn.
  void DrawMask(Color const &color, Buffer const &mask, int16_t x, int16_t y,
                Rectangle const &clip);

  // Draws the whole of `other` with its top-left corner at (x, y). `other`
  // must not be this canvas or share its pixels.
  void DrawCanvas(Canvas const &other, int16_t x, int16_t y);

  void FillRects(Color const &color, Rectangle const *rectangles, int count);

  void FillRect(Color const &color, Rectangle const &rect) {
    return FillRects(color, &rect, 1);
  }

  // inner stroke
  void StrokeRect(Color const &color, Rectangle const &rect);

  void HLine(Color const &color, int16_t x, int16_t y, uint16_t length,
             uint16_t thickness = 1) {
    FillRect(color, Rectangle{x, y, length, thickness});
  }

  void VLine(Color const &color, int16_t x, int16_t y, uint16_t length,
             uint16_t thickness = 1) {
    FillRect(color, Rectangle{x, y, thickness, length});
  }
};

} // namespace NC::Winland::Draw

#endif
