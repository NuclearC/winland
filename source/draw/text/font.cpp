#include "font.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <cstdint>
#include <print>

namespace NC::Winland::Draw::Text {
namespace {

// ---- FreeType library ------------------------------------------------------

// One FT_Library shared by every Font; freed when the last Font goes.
std::shared_ptr<FT_LibraryRec_> SharedLibrary() {
  static std::weak_ptr<FT_LibraryRec_> shared;
  if (auto lib = shared.lock()) {
    return lib;
  }
  FT_Library raw = nullptr;
  if (FT_Init_FreeType(&raw) != 0) {
    return nullptr;
  }
  std::shared_ptr<FT_LibraryRec_> lib(raw, FT_Done_FreeType);
  shared = lib;
  return lib;
}

// ---- UTF-8 -----------------------------------------------------------------

constexpr char32_t kReplacement = 0xFFFD;

// Decodes the code point at `pos` and advances past it. Malformed input
// yields U+FFFD and skips one byte.
char32_t NextCodePoint(std::string_view s, size_t &pos) {
  const auto b0 = static_cast<unsigned char>(s[pos++]);
  if (b0 < 0x80) {
    return b0;
  }

  int extra;
  char32_t cp;
  char32_t min;
  if ((b0 & 0xE0) == 0xC0) {
    extra = 1, cp = b0 & 0x1F, min = 0x80;
  } else if ((b0 & 0xF0) == 0xE0) {
    extra = 2, cp = b0 & 0x0F, min = 0x800;
  } else if ((b0 & 0xF8) == 0xF0) {
    extra = 3, cp = b0 & 0x07, min = 0x10000;
  } else {
    return kReplacement;
  }

  if (pos + extra > s.size()) {
    return kReplacement;
  }
  for (int i = 0; i < extra; ++i) {
    const auto b = static_cast<unsigned char>(s[pos + i]);
    if ((b & 0xC0) != 0x80) {
      return kReplacement;
    }
    cp = (cp << 6) | (b & 0x3F);
  }
  if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
    return kReplacement;
  }
  pos += extra;
  return cp;
}

// ---- Layout ----------------------------------------------------------------

int CeilPixels(FT_Pos v) { return static_cast<int>((v + 63) >> 6); }
int RoundPixels(FT_Pos v) { return static_cast<int>((v + 32) >> 6); }

// Glyph index for `cp`, 0 (.notdef / the font's default char) if missing.
//
// With a Unicode charmap the code point is looked up directly. Fonts without
// one (e.g. Windows .fon) use their own 8-bit code page; for those, code
// points below 256 are passed through as-is, which is right for ASCII and
// close for Latin-1 in cp1252 fonts.
FT_UInt GlyphIndex(FT_Face face, char32_t cp) {
  if (!face->charmap) {
    return 0;
  }
  if (face->charmap->encoding != FT_ENCODING_UNICODE && cp > 0xFF) {
    return 0;
  }
  return FT_Get_Char_Index(face, cp);
}

// Loads each glyph of `utf8` into the face's slot with `load_flags` and calls
// fn(pen_x, slot), pen_x in whole pixels. Each advance grows by `extra`
// pixels. Returns the final pen position.
template <typename Fn>
int ForEachGlyph(FT_Face face, std::string_view utf8, FT_Int32 load_flags,
                 int extra, Fn &&fn) {
  const bool kerning = FT_HAS_KERNING(face);
  FT_Pos pen = 0; // 26.6
  FT_UInt previous = 0;

  for (size_t pos = 0; pos < utf8.size();) {
    const char32_t cp = NextCodePoint(utf8, pos);
    const FT_UInt index = GlyphIndex(face, cp);

    if (kerning && previous && index) {
      FT_Vector delta;
      if (FT_Get_Kerning(face, previous, index, FT_KERNING_DEFAULT, &delta) ==
          0) {
        pen += delta.x;
      }
    }
    previous = index;

    if (FT_Load_Glyph(face, index, load_flags) != 0) {
      continue;
    }
    fn(RoundPixels(pen), face->glyph);
    pen += face->glyph->advance.x + extra * 64;
  }
  return RoundPixels(pen);
}

// Adds a rendered glyph bitmap into `mask` at (x, y), keeping the higher
// coverage where glyphs overlap and clipping to the mask.
void BlitGlyph(const FT_Bitmap &bitmap, Buffer &mask, int x, int y) {
  const int rows = static_cast<int>(bitmap.rows);
  const int cols = static_cast<int>(bitmap.width);
  const int pitch = bitmap.pitch;

  for (int row = 0; row < rows; ++row) {
    const int dy = y + row;
    if (dy < 0 || dy >= mask.GetHeight()) {
      continue;
    }
    // A negative pitch means the rows are stored bottom-up.
    const unsigned char *src = pitch >= 0
                                   ? bitmap.buffer + row * pitch
                                   : bitmap.buffer + (rows - 1 - row) * -pitch;
    uint8_t *dst = mask.GetRow(dy);

    for (int col = 0; col < cols; ++col) {
      const int dx = x + col;
      if (dx < 0 || dx >= mask.GetWidth()) {
        continue;
      }
      uint8_t value;
      if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO) {
        value = (src[col >> 3] & (0x80 >> (col & 7))) ? 0xFF : 0;
      } else { // FT_PIXEL_MODE_GRAY
        value = src[col];
      }
      dst[dx] = std::max(dst[dx], value);
    }
  }
}

// Sets the face's size and returns it in pixels, or -1 on failure.
//
// Scalable fonts take any size > 0. Bitmap fonts (.fon, .pcf, .bdf, ...)
// only have fixed strikes: the one whose height is closest to `pixel_size` is
// picked, or the first one when `pixel_size` is 0. Without a size selected
// the face's metrics are all 0 and nothing renders.
int SelectSize(FT_Face face, int pixel_size) {
  if (FT_IS_SCALABLE(face)) {
    if (pixel_size <= 0 ||
        FT_Set_Pixel_Sizes(face, 0, static_cast<FT_UInt>(pixel_size)) != 0) {
      return -1;
    }
    return pixel_size;
  }

  if (!FT_HAS_FIXED_SIZES(face) || face->num_fixed_sizes <= 0) {
    return -1;
  }
  int best = 0;
  if (pixel_size > 0) {
    for (int i = 1; i < face->num_fixed_sizes; ++i) {
      const int d_best = std::abs(face->available_sizes[best].height - pixel_size);
      const int d_i = std::abs(face->available_sizes[i].height - pixel_size);
      if (d_i < d_best) {
        best = i;
      }
    }
  }
  if (FT_Select_Size(face, best) != 0) {
    return -1;
  }
  return face->available_sizes[best].height;
}

} // namespace

std::shared_ptr<Font> Font::Load(const std::string &path, int pixel_size,
                                 int face_index) {
  if (pixel_size < 0) {
    return nullptr;
  }
  auto library = SharedLibrary();
  if (!library) {
    std::println("failed to load freetype");
    return nullptr;
  }

  FT_Face face = nullptr;
  if (FT_New_Face(library.get(), path.c_str(), face_index, &face) != 0) {
    std::println("failed to load font 2");
    return nullptr;
  }
  const int size = SelectSize(face, pixel_size);
  if (size < 0) {
    std::println("failed to set pixel size");
    FT_Done_Face(face);
    return nullptr;
  }
  // FreeType only picks a Unicode charmap by itself. Fonts with none (e.g.
  // .fon) are left with no charmap and every lookup gives glyph 0, so fall
  // back to the font's own map.
  if (!face->charmap && face->num_charmaps > 0) {
    FT_Set_Charmap(face, face->charmaps[0]);
  }
  // The constructor is private, so make_shared can't reach it.
  return std::shared_ptr<Font>(new Font(std::move(library), face, size));
}

int Font::CountFaces(const std::string &path) {
  const auto library = SharedLibrary();
  FT_Face face = nullptr;
  // Index -1 only looks at what is there.
  if (!library || FT_New_Face(library.get(), path.c_str(), -1, &face) != 0) {
    return 0;
  }
  const auto count = static_cast<int>(face->num_faces);
  FT_Done_Face(face);
  return count;
}

Font::Font(std::shared_ptr<FT_LibraryRec_> library, FT_FaceRec_ *face,
           int pixel_size, int bold_x, int bold_y)
    : library_(std::move(library)), face_(face), pixel_size_(pixel_size),
      bold_x_(bold_x), bold_y_(bold_y) {
  const FT_Size_Metrics &m = face_->size->metrics;
  ascent_ = CeilPixels(m.ascender);
  descent_ = CeilPixels(-m.descender) + bold_y_; // the copies below
  line_height_ = CeilPixels(m.height) + bold_y_;
}

std::shared_ptr<Font> Font::MakeBold(int x, int y) const {
  // Each Font lets go of its reference to the face.
  if (FT_Reference_Face(face_) != 0) {
    return nullptr;
  }
  return std::shared_ptr<Font>(
      new Font(library_, face_, pixel_size_, std::max(0, x), std::max(0, y)));
}

Font::~Font() {
  // Faces must go before the library; library_ is released after this.
  FT_Done_Face(face_);
}

int Font::MeasureWidth(std::string_view utf8) const {
  return ForEachGlyph(face_, utf8, FT_LOAD_DEFAULT, bold_x_,
                      [](int, FT_GlyphSlot) {});
}

RenderedText Font::Render(std::string_view utf8) const {
  // Pass 1: find how far the ink reaches either side of the pen's travel.
  int left = 0, right = 0;
  const int advance = ForEachGlyph(
      face_, utf8, FT_LOAD_DEFAULT, bold_x_, [&](int pen, FT_GlyphSlot g) {
        const FT_Glyph_Metrics &m = g->metrics;
        left = std::min(left, pen + static_cast<int>(m.horiBearingX >> 6));
        right = std::max(right, pen + CeilPixels(m.horiBearingX + m.width) +
                                    bold_x_);
      });
  right = std::max(right, advance);

  RenderedText out;
  out.origin_x = -left;
  out.baseline = ascent_;
  out.mask = Buffer(right - left, ascent_ + descent_, Buffer::Format::kA8);
  if (out.mask.IsEmpty()) {
    return out;
  }

  // Pass 2: render each glyph and add it to the mask, with its copies when
  // bold (the mask keeps the most coverage: an OR for bitmap fonts).
  ForEachGlyph(
      face_, utf8, FT_LOAD_RENDER, bold_x_, [&](int pen, FT_GlyphSlot g) {
        const int x = out.origin_x + pen + g->bitmap_left;
        const int y = out.baseline - g->bitmap_top;
        for (int dy = 0; dy <= bold_y_; ++dy) {
          for (int dx = 0; dx <= bold_x_; ++dx) {
            BlitGlyph(g->bitmap, out.mask, x + dx, y + dy);
          }
        }
      });
  return out;
}

} // namespace NC::Winland::Draw::Text
