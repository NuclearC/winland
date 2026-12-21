#include "scale.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include <pixman.h>

namespace NC::Winland::Draw {
namespace {

// Picks how `image` is sampled, with `scale_x` x `scale_y` of its pixels for
// each resulting one.
void SetSmoothFilter(pixman_image_t *image, double scale_x, double scale_y) {
  if (scale_x > 1 || scale_y > 1) {
    // Shrinking: average all the pixels that end up in one. Bilinear would
    // only look at four of them and skip the rest.
    int count = 0;
    pixman_fixed_t *params = pixman_filter_create_separable_convolution(
        &count, pixman_double_to_fixed(std::max(scale_x, 1.0)),
        pixman_double_to_fixed(std::max(scale_y, 1.0)), PIXMAN_KERNEL_LINEAR,
        PIXMAN_KERNEL_LINEAR, PIXMAN_KERNEL_BOX, PIXMAN_KERNEL_BOX, 4, 4);
    if (params) {
      const bool set = pixman_image_set_filter(
          image, PIXMAN_FILTER_SEPARABLE_CONVOLUTION, params, count);
      std::free(params); // pixman keeps a copy
      if (set) {
        return;
      }
    }
  }
  pixman_image_set_filter(image, PIXMAN_FILTER_BILINEAR, nullptr, 0);
}

} // namespace

Buffer ScaleBuffer(Buffer const &source, SourceArea const &area, int width,
                   int height) {
  if (source.IsEmpty() || area.width <= 0 || area.height <= 0 || width <= 0 ||
      height <= 0) {
    return {};
  }
  // An image of our own over the same pixels (only read), as the source's
  // can't be given a transform without changing how others draw it.
  auto *pixels = reinterpret_cast<std::uint32_t *>(
      const_cast<std::uint8_t *>(source.GetData()));
  pixman_image_t *image =
      pixman_image_create_bits(PIXMAN_a8r8g8b8, source.GetWidth(),
                               source.GetHeight(), pixels, source.GetStride());
  if (!image) {
    return {};
  }

  const double scale_x = area.width / width;
  const double scale_y = area.height / height;
  // From the result to the source.
  pixman_transform_t transform;
  pixman_transform_init_scale(&transform, pixman_double_to_fixed(scale_x),
                              pixman_double_to_fixed(scale_y));
  transform.matrix[0][2] = pixman_double_to_fixed(area.x);
  transform.matrix[1][2] = pixman_double_to_fixed(area.y);
  pixman_image_set_transform(image, &transform);
  SetSmoothFilter(image, scale_x, scale_y);
  // So the edges don't fade out.
  pixman_image_set_repeat(image, PIXMAN_REPEAT_PAD);

  Buffer result(width, height, Buffer::Format::kARGB32);
  pixman_image_composite32(PIXMAN_OP_SRC, image, nullptr, result.GetImage(), 0,
                           0, 0, 0, 0, 0, width, height);
  pixman_image_unref(image);
  return result;
}

} // namespace NC::Winland::Draw
