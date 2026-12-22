#ifndef WINLAND_DRAW_IMAGE_FILE_H_
#define WINLAND_DRAW_IMAGE_FILE_H_

#include "draw/buffer.h"

#include <memory>
#include <string>

namespace NC::Winland::Draw {

// Reads a picture into a kARGB32 buffer, ready for Canvas::DrawBuffer, with
// stb_image: JPEG, PNG, BMP, GIF (the first frame), TGA, PSD, PIC, PNM or HDR.
// Returns null if it can't be read or decoded, or is bigger than
// kMaxImageSize on a side.
std::shared_ptr<const Buffer> LoadImageFile(const std::string &path);

// Keeps sizes within what drawing coordinates (16 bit) can express.
inline constexpr int kMaxImageSize = 16384;

} // namespace NC::Winland::Draw

#endif
