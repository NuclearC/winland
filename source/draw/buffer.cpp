#include "buffer.h"

#include <utility>

namespace NC::Winland::Draw {
namespace {

constexpr int BytesPerPixel(Buffer::Format format) {
  return format == Buffer::Format::kA8 ? 1 : 4;
}

constexpr pixman_format_code_t PixmanFormat(Buffer::Format format) {
  return format == Buffer::Format::kA8 ? PIXMAN_a8 : PIXMAN_a8r8g8b8;
}

} // namespace

Buffer::Buffer(int width, int height, Format format) : format_(format) {
  if (width <= 0 || height <= 0) {
    return;
  }
  width_ = width;
  height_ = height;
  // pixman needs every row aligned to 4 bytes.
  stride_ = (width * BytesPerPixel(format) + 3) & ~3;
  pixels_ = std::make_unique<uint8_t[]>(stride_ * height); // zeroed
  px_ = pixman_image_create_bits(PixmanFormat(format), width, height,
                                 reinterpret_cast<uint32_t *>(pixels_.get()),
                                 stride_);
}

Buffer::Buffer(Buffer &&other) noexcept
    : pixels_(std::move(other.pixels_)), width_(other.width_),
      height_(other.height_), stride_(other.stride_), format_(other.format_),
      px_(std::exchange(other.px_, nullptr)) {
  other.width_ = other.height_ = other.stride_ = 0;
}

Buffer &Buffer::operator=(Buffer &&other) noexcept {
  if (this != &other) {
    Release();
    pixels_ = std::move(other.pixels_);
    width_ = std::exchange(other.width_, 0);
    height_ = std::exchange(other.height_, 0);
    stride_ = std::exchange(other.stride_, 0);
    format_ = other.format_;
    px_ = std::exchange(other.px_, nullptr);
  }
  return *this;
}

Buffer::~Buffer() { Release(); }

void Buffer::Release() {
  // The image only borrows the pixels; drop it before them.
  if (px_) {
    pixman_image_unref(px_);
    px_ = nullptr;
  }
  pixels_.reset();
}

} // namespace NC::Winland::Draw
