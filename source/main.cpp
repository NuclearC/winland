#include "compositor.h"
#include "draw/controls/text/theme_fonts.h"
#include "draw/theme.h"
#include "util/resources.h"

#include <cstdio>
#include <print>
#include <string>
#include <string_view>
#include <utility>

using namespace NC::Winland;

namespace {

constexpr const char *kThemePath = "./resources/theme.ini";

// Sends stdout and stderr (ours, wlroots' and those of the clients we
// start, which inherit them) to `path`, appending. For running on a VT,
// where the compositor draws over the terminal.
bool RedirectOutput(const char *path) {
  if (!std::freopen(path, "a", stdout) || !std::freopen(path, "a", stderr)) {
    return false;
  }
  // Line by line, so the log is complete up to a crash or a hang.
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  std::setvbuf(stderr, nullptr, _IONBF, 0);
  return true;
}

} // namespace

int main(int argc, char **argv) {
  // winland [--log FILE]
  for (int i = 1; i < argc; ++i) {
    if (std::string_view(argv[i]) == "--log" && i + 1 < argc) {
      const char *path = argv[++i];
      if (!RedirectOutput(path)) {
        std::println(stderr, "can't write to {}", path);
        return -1;
      }
    }
  }

  const std::string theme_path = Util::GetResourcePath(kThemePath);
  Draw::Theme::Load(theme_path); // without it, the defaults

  Draw::Controls::ThemeFonts fonts;
  if (!fonts.Update()) {
    std::println("failed to load the fonts");
    return -1;
  }

  Compositor compositor(std::move(fonts), theme_path);
  if (compositor.Run() != Backend::RunResult::kSuccess) {
    std::println("backend run failed");
  }
  return 0;
}
