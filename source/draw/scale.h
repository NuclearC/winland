#ifndef WINLAND_DRAW_SCALE_H_
#define WINLAND_DRAW_SCALE_H_

#include "draw/buffer.h"

namespace NC::Winland::Draw {

// Part of a buffer, in its pixels. Need not start or end on whole ones.
struct SourceArea {
  double x, y, width, height;
};

// A new buffer of the given size showing `area` of `source` (both kARGB32),
// smoothly scaled. Slow: do it once and keep the result. Empty if any size
// is.
Buffer ScaleBuffer(Buffer const &source, SourceArea const &area, int width,
                   int height);

} // namespace NC::Winland::Draw

#endif
