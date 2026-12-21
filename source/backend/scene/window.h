#ifndef WINLAND_BACKEND_SCENE_WINDOW_H_
#define WINLAND_BACKEND_SCENE_WINDOW_H_

#include <cstdint>

struct WlrWindow;

namespace NC::Winland::Backend::Shell {
class Toplevel;
}

namespace NC::Winland::Backend::Scene {

// A CPU-drawn image in the compositor's window layer, above the output
// canvases, positioned in layout coordinates (the cursor's). Created by
// Backend::CreateWindow. Safe to outlive the Backend: it then does nothing.
class Window {
public:
  explicit Window(WlrWindow *handle);
  Window(const Window &) = delete;
  Window &operator=(const Window &) = delete;
  ~Window();

  struct Pixels {
    // Premultiplied ARGB8888, native byte order. Null on failure.
    std::uint8_t *data;
    int stride; // bytes per row
  };

  // Pixels to draw a width x height image into. They keep the previous
  // image unless the size grew (or shrank a lot): then they are cleared.
  // Nothing shows until Commit.
  Pixels Map(int width, int height);
  // Shows what was drawn since Map.
  void Commit();

  void SetPosition(int x, int y);
  void RaiseToTop();
  void SetVisible(bool visible);

  // Shows the client's content inside this window, above its own image,
  // with the client's top-left corner at (x, y) in the window, cropped to
  // width x height (its popups aren't; an empty area doesn't crop). It then
  // moves, stacks and hides with the window. Call again to change the area.
  void AttachToplevel(Shell::Toplevel &toplevel, int x, int y, int width,
                      int height);

private:
  WlrWindow *handle_;
};

} // namespace NC::Winland::Backend::Scene

#endif
