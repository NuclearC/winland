#ifndef WINLAND_DESKTOP_CLIENT_VIEW_H_
#define WINLAND_DESKTOP_CLIENT_VIEW_H_

#include "draw/controls/control.h"

namespace NC::Winland::Backend::Shell {
class Toplevel;
}

namespace NC::Winland::Desktop {

class WindowManager;

// Stands for a client's content in the control tree: a frame's client area.
// Draws nothing (the client's own pixels show above the frame in the
// scene); passes pointer input on to the client.
class ClientView : public Draw::Controls::Control {
public:
  ClientView(WindowManager &manager, Backend::Shell::Toplevel &toplevel)
      : manager_(manager), toplevel_(toplevel) {}

protected:
  bool OnInput(const Draw::Controls::Input &input) override;

private:
  WindowManager &manager_;
  Backend::Shell::Toplevel &toplevel_;
};

} // namespace NC::Winland::Desktop

#endif
