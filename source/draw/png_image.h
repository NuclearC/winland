#ifndef WINLAND_DRAW_PNG_IMAGE_H_
#define WINLAND_DRAW_PNG_IMAGE_H_

#include "draw/buffer.h"

#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace NC::Winland::Draw {

// Reads a PNG into a kARGB32 buffer, ready for Canvas::DrawBuffer. Any kind
// of PNG works (palette, grey, 16 bit, interlaced, with or without alpha).
// Returns null if it can't be read, isn't a valid PNG, or is bigger than
// kMaxPngSize on a side.
//
// Shared, so several controls can show one image: load it once and pass it
// around; caching is up to the caller.
std::shared_ptr<const Buffer> LoadPng(const std::string &path);
// Same, from the contents of a PNG file in memory.
std::shared_ptr<const Buffer> DecodePng(std::span<const std::uint8_t> data);

// Keeps sizes within what drawing coordinates (16 bit) can express.
inline constexpr int kMaxPngSize = 16384;

} // namespace NC::Winland::Draw

#endif
