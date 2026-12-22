#include "image_file.h"

#include <cstdint>
#include <cstdlib>
#include <memory>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_MAX_DIMENSIONS 16384 // kMaxImageSize; checked below
#include "stb/stb_image.h"

namespace NC::Winland::Draw {

static_assert(STBI_MAX_DIMENSIONS == kMaxImageSize);

std::shared_ptr<const Buffer> LoadImageFile(const std::string &path) {
  int width = 0, height = 0, channels = 0;
  // Always RGBA, whatever the file has.
  const std::unique_ptr<stbi_uc, void (*)(void *)> pixels(
      stbi_load(path.c_str(), &width, &height, &channels, 4), stbi_image_free);
  if (!pixels) {
    return nullptr;
  }

  auto buffer =
      std::make_shared<Buffer>(width, height, Buffer::Format::kARGB32);
  for (int y = 0; y < height; ++y) {
    const stbi_uc *in = pixels.get() + static_cast<std::size_t>(y) * width * 4;
    auto *out = reinterpret_cast<std::uint32_t *>(buffer->GetRow(y));
    for (int x = 0; x < width; ++x, in += 4) {
      // Straight alpha in; the canvas wants it multiplied in.
      const std::uint32_t a = in[3];
      const auto scale = [a](std::uint32_t c) { return (c * a + 127) / 255; };
      out[x] = a << 24 | scale(in[0]) << 16 | scale(in[1]) << 8 | scale(in[2]);
    }
  }
  return buffer;
}

} // namespace NC::Winland::Draw
