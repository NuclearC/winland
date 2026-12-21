#include "app/application.h"
#include "draw/controls/dialog.h"
#include "program_manager.h"
#include "programs.h"

#include <functional>
#include <string>

namespace App = NC::Winland::App;

namespace {

// Our Wayland app_id.
constexpr const char *kAppId = "progman";
constexpr const char *kTitle = "Program Manager (on LSD and shrooms)";

constexpr NC::Winland::Draw::Controls::Size kInitialSize{640, 440};

const Progman::Program kShutDown{
    .name = "Shutdown", .command = "systemctl poweroff", .icon = {}};

} // namespace

int main(int /*argc*/, char * /*argv*/[]) {
  App::Application app;
  if (!app.Init("Program Manager", kAppId)) {
    return 1;
  }
  app.SetIcon("PROGM001.PNG");
  App::Window *window = app.OpenMainWindow(kTitle, kInitialSize);
  if (!window) {
    return 1;
  }
  Progman::ProgramManager manager(Progman::LoadInstalledPrograms(),
                                  {app.GetFont(), app.GetLightFont(),
                                   app.GetControlFont()});
  app.SetOnThemeChanged(
      std::bind_front(&Progman::ProgramManager::Layout, &manager));
  manager.SetOnExit(std::bind_front(&App::Application::Quit, &app));
  manager.SetOnOpenDialog([&app](NC::Winland::Draw::Controls::Dialog &dialog) {
    app.OpenDialog(dialog);
  });
  manager.SetOnOpenWindowMenu(
      std::bind_front(&App::Window::ShowSystemMenu, window));
  // "Program Manager - [Main]" while Main is maximized.
  manager.SetOnMaximizedGroupChanged([window](const std::string &group) {
    window->SetTitle(group.empty()
                         ? std::string(kTitle)
                         : std::string(kTitle) + " - [" + group + "]");
  });

  const std::string unsaved = "Unsaved work in open programs will be lost.";
  const auto log_off = [&] {
    app.Confirm("Logoff Winland",
                {"This will end your Winland session.", unsaved},
                std::bind_front(&App::ShellClient::LogOff, &app.GetShell()));
  };
  const auto shut_down = [&] {
    app.Confirm("Shutdown Computer",
                {"This will turn off the computer.", unsaved},
                std::bind_front(&Progman::Launch, kShutDown));
  };
  window->SetHasMenuBar(true);
  window->SetSystemMenuItems({{"&Logoff...", log_off},
                              // Not S: that is Size.
                              {"Sh&utdown...", shut_down}});
  app.Run(manager);
  return 0;
}
