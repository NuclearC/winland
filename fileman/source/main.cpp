#include "app/application.h"
#include "file_manager.h"

#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace App = NC::Winland::App;

// fileman [folder]: shows the folder, or else the home folder.
int main(int argc, char *argv[]) {
  App::Application app;
  if (!app.Init("File Manager", "fileman")) {
    return 1;
  }
  app.SetIcon("WINFI001.PNG");
  App::Window *window = app.OpenMainWindow("File Manager", {720, 500});
  if (!window) {
    return 1;
  }
  const char *home = std::getenv("HOME");
  std::error_code error;
  const auto start = std::filesystem::absolute(argc > 1 ? argv[1]
                                               : home   ? home
                                                        : "/",
                                               error);
  Fileman::FileManager manager(app, *window, error ? "/" : start);
  app.Run(manager);
  return 0;
}
