#ifndef WINLAND_DRAW_BUFFER_H_
#define WINLAND_DRAW_BUFFER_H_

#include <cstdint>
#include <memory>

#include <pixman.h>

namespace NC::Winland::Draw {

// An owning block of pixels that can be drawn onto a Canvas.
//
// kARGB32 buffers hold premultiplied colour pixels (the same format as the
// canvas). kA8 buffers hold coverage only, e.g. rendered text: draw them with
// Canvas::DrawMask to give them a colour. Move-only.
class Buffer {
public:
  enum class Format { kA8, kARGB32 };

  // An empty buffer (0x0). Drawing it does nothing.
  Buffer() = default;
  // A buffer of the given size, cleared to transparent.
  Buffer(int width, int height, Format format);

  Buffer(Buffer &&other) noexcept;
  Buffer &operator=(Buffer &&other) noexcept;
  Buffer(const Buffer &) = delete;
  Buffer &operator=(const Buffer &) = delete;
  ~Buffer();

  int GetWidth() const { return width_; }
  int GetHeight() const { return height_; }
  int GetStride() const { return stride_; } // bytes per row
  Format GetFormat() const { return format_; }
  bool IsEmpty() const { return width_ == 0 || height_ == 0; }

  uint8_t *GetData() { return pixels_.get(); }
  const uint8_t *GetData() const { return pixels_.get(); }
  uint8_t *GetRow(int y) { return pixels_.get() + y * stride_; }
  const uint8_t *GetRow(int y) const { return pixels_.get() + y * stride_; }

  // Null when empty.
  pixman_image_t *GetImage() const { return px_; }

private:
  void Release();

  std::unique_ptr<uint8_t[]> pixels_;
  int width_ = 0, height_ = 0, stride_ = 0;
  Format format_ = Format::kARGB32;
  pixman_image_t *px_ = nullptr;
};

} // namespace NC::Winland::Draw

#endif
