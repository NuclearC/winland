#ifndef WINLAND_COMPOSITOR_H_
#define WINLAND_COMPOSITOR_H_

#include "backend/backend.h"
#include "backend/input/device.h"
#include "backend/output/output.h"
#include "desktop/shell.h"
#include "draw/controls/text/theme_fonts.h"
#include "util/file_watch.h"

#include <memory>
#include <string>
#include <vector>

namespace NC::Winland {

// Connects the backend to the shell: keeps the input devices and outputs, and
// passes their events on.
class Compositor {
public:
  // `theme_path` is the file the theme was loaded from; it is loaded again
  // whenever it is saved.
  Compositor(Draw::Controls::ThemeFonts fonts, std::string theme_path);
  // The callbacks hold a pointer to us.
  Compositor(const Compositor &) = delete;
  Compositor &operator=(const Compositor &) = delete;

  // Returns when the user quits, or the backend fails to start.
  Backend::RunResult Run();

private:
  void AddInputDevice(std::shared_ptr<Backend::Input::Device> device);
  void AddOutput(std::shared_ptr<Backend::Output::Output> output);
  void OnOutputRemoved();
  void OnThemeFileReady();

  std::string theme_path_;
  Util::FileWatch theme_watch_; // before the backend, which waits for it
  // Before the backend, so it outlives the callbacks using it. Its windows
  // may outlive the backend; they turn inert when it goes.
  Desktop::Shell shell_;
  Backend::Backend backend_;
  // After the backend, so they are destroyed before it.
  std::vector<std::shared_ptr<Backend::Input::Device>> input_devices_;
  // The desktop is on the first connected output, which is at the layout's
  // origin.
  std::vector<std::shared_ptr<Backend::Output::Output>> outputs_;
};

} // namespace NC::Winland

#endif
