#ifndef WINLAND_DRAW_TEXT_FONT_H_
#define WINLAND_DRAW_TEXT_FONT_H_

#include "draw/buffer.h"

#include <memory>
#include <string>
#include <string_view>

// FreeType's handle types, so users don't need its headers.
struct FT_LibraryRec_;
struct FT_FaceRec_;

namespace NC::Winland::Draw::Text {

// Text rendered by Font::Render.
struct RenderedText {
  // Coverage of the text, kA8. Draw it with Canvas::DrawMask.
  Buffer mask;
  // Where the pen started inside `mask`: x of the first glyph's origin and y
  // of the baseline. To put the baseline's start at (bx, by), draw the mask
  // at (bx - origin_x, by - baseline). origin_x is 0 unless the first glyph
  // reaches left of its origin.
  int origin_x = 0;
  int baseline = 0;
};

// One typeface at one pixel size: the shared (flyweight) part of drawing
// text. The text and colour are supplied per call. Load one per
// (file, size) and share it; caching is up to the caller.
//
// Not thread-safe: Render and Measure use the face's glyph slot.
class Font {
public:
  // Loads the face `face_index` from `path` at `pixel_size` pixels (em
  // height). Returns null if the file can't be read or the size can't be set.
  static std::shared_ptr<Font> Load(const std::string &path, int pixel_size,
                                    int face_index = 0);

  // How many faces the file has; 0 if it can't be read. In a .fon, each size
  // is a face of its own.
  static int CountFaces(const std::string &path);

  // The same face and size made bold by hand: each glyph is drawn again
  // `x` pixels to the right and `y` down (and both), so its strokes are
  // that much thicker, and each advance grows by `x`. The line grows by `y`
  // at the bottom. Shares the face with this one.
  std::shared_ptr<Font> MakeBold(int x = 1, int y = 1) const;
  int GetBoldX() const { return bold_x_; }
  int GetBoldY() const { return bold_y_; }

  Font(const Font &) = delete;
  Font &operator=(const Font &) = delete;
  ~Font();

  int GetPixelSize() const { return pixel_size_; }
  // Distance from the baseline to the top / bottom of the line, both >= 0.
  int GetAscent() const { return ascent_; }
  int GetDescent() const { return descent_; }
  // Baseline-to-baseline distance.
  int GetLineHeight() const { return line_height_; }

  // Width the pen moves when drawing `utf8` (what to use for layout).
  int MeasureWidth(std::string_view utf8) const;

  // Renders `utf8` on a single line. The mask is GetAscent() + GetDescent()
  // tall with the baseline at GetAscent(). Newlines are not handled. Invalid
  // UTF-8 renders as U+FFFD.
  RenderedText Render(std::string_view utf8) const;

private:
  Font(std::shared_ptr<FT_LibraryRec_> library, FT_FaceRec_ *face,
       int pixel_size, int bold_x = 0, int bold_y = 0);

  // Keeps FreeType alive for as long as any face uses it.
  std::shared_ptr<FT_LibraryRec_> library_;
  FT_FaceRec_ *face_;
  int pixel_size_;
  int bold_x_, bold_y_; // see MakeBold; 0 for neither
  int ascent_, descent_, line_height_;
};

} // namespace NC::Winland::Draw::Text

#endif
