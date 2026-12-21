#ifndef WINLAND_DRAW_SURFACE_H_
#define WINLAND_DRAW_SURFACE_H_

#include <cstdint>

namespace NC::Winland::Draw {

// Somewhere a control tree draws to on its own, separately from its
// parent's pixels (e.g. a top-level frame's scene buffer). Moving, stacking
// or hiding it doesn't need its contents drawn again.
class Surface {
public:
  virtual ~Surface() = default;

  struct Pixels {
    // Premultiplied ARGB8888, native byte order (what Canvas takes). Null
    // on failure.
    std::uint8_t *data;
    int stride; // bytes per row
  };

  // Pixels to draw a width x height image into. Their contents are
  // unspecified: draw everything. Nothing shows until Commit.
  virtual Pixels Map(int width, int height) = 0;
  // Shows what was drawn since Map.
  virtual void Commit() = 0;

  // Where the image's top-left corner shows, in the same coordinates as the
  // root control's.
  virtual void SetPosition(int x, int y) = 0;
  // Moves it above every other surface.
  virtual void RaiseToTop() = 0;
  virtual void SetVisible(bool visible) = 0;
};

} // namespace NC::Winland::Draw

#endif
