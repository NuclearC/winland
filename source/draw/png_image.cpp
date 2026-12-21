#include "png_image.h"

#include <bit>

#include <png.h>

namespace NC::Winland::Draw {
namespace {

// Bytes of a native-endian 0xAARRGGBB pixel, in memory order.
constexpr png_uint_32 kNativeArgb = std::endian::native == std::endian::little
                                        ? PNG_FORMAT_BGRA
                                        : PNG_FORMAT_ARGB;

// libpng gives straight alpha; the canvas wants it multiplied in.
void Premultiply(Buffer &buffer) {
  for (int y = 0; y < buffer.GetHeight(); ++y) {
    auto *row = reinterpret_cast<std::uint32_t *>(buffer.GetRow(y));
    for (int x = 0; x < buffer.GetWidth(); ++x) {
      const std::uint32_t p = row[x];
      const std::uint32_t a = p >> 24;
      if (a == 0xff) {
        continue;
      }
      const auto scale = [a](std::uint32_t c) {
        return ((c & 0xff) * a + 127) / 255;
      };
      row[x] = a << 24 | scale(p >> 16) << 16 | scale(p >> 8) << 8 | scale(p);
    }
  }
}

// Decodes an image whose header has been read.
std::shared_ptr<const Buffer> Finish(png_image &image) {
  if (image.width > kMaxPngSize || image.height > kMaxPngSize) {
    return nullptr;
  }
  image.format = kNativeArgb;
  auto buffer = std::make_shared<Buffer>(static_cast<int>(image.width),
                                         static_cast<int>(image.height),
                                         Buffer::Format::kARGB32);
  if (!png_image_finish_read(&image, nullptr, buffer->GetData(),
                             buffer->GetStride(), nullptr)) {
    return nullptr;
  }
  Premultiply(*buffer);
  return buffer;
}

// libpng's simplified reader. Frees what it holds, however reading ends.
struct Reader {
  png_image image{};
  Reader() { image.version = PNG_IMAGE_VERSION; }
  Reader(const Reader &) = delete;
  Reader &operator=(const Reader &) = delete;
  ~Reader() { png_image_free(&image); }
};

} // namespace

std::shared_ptr<const Buffer> LoadPng(const std::string &path) {
  Reader reader;
  if (!png_image_begin_read_from_file(&reader.image, path.c_str())) {
    return nullptr;
  }
  return Finish(reader.image);
}

std::shared_ptr<const Buffer> DecodePng(std::span<const std::uint8_t> data) {
  Reader reader;
  if (!png_image_begin_read_from_memory(&reader.image, data.data(),
                                        data.size())) {
    return nullptr;
  }
  return Finish(reader.image);
}

} // namespace NC::Winland::Draw
