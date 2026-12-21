#include "window.h"

#include "backend/shell/toplevel.h"
#include "backend/wlr/wlrwindow.h"

namespace NC::Winland::Backend::Scene {

Window::Window(WlrWindow *handle) : handle_(handle) {}

Window::~Window() { WlrWindowDestroy(handle_); }

Window::Pixels Window::Map(int width, int height) {
  int stride = 0;
  void *data = WlrWindowMap(handle_, width, height, &stride);
  return Pixels{static_cast<std::uint8_t *>(data), stride};
}

void Window::Commit() { WlrWindowCommit(handle_); }

void Window::SetPosition(int x, int y) { WlrWindowSetPosition(handle_, x, y); }

void Window::RaiseToTop() { WlrWindowRaiseToTop(handle_); }

void Window::AttachToplevel(Shell::Toplevel &toplevel, int x, int y,
                            int width, int height) {
  WlrWindowAttachToplevel(handle_, toplevel.GetHandle(), x, y, width,
                          height);
}

void Window::SetVisible(bool visible) {
  WlrWindowSetVisible(handle_, visible ? 1 : 0);
}

} // namespace NC::Winland::Backend::Scene
