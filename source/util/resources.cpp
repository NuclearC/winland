#include "resources.h"

#include <filesystem>
#include <system_error>

#include <unistd.h>

namespace NC::Winland::Util {
namespace {

namespace fs = std::filesystem;

// The folder the executable is in. Empty if unknown.
const fs::path &GetProgramFolder() {
  static const fs::path folder = [] {
    std::error_code error;
    return fs::read_symlink("/proc/self/exe", error).parent_path();
  }();
  return folder;
}

// The folder that has the resources folder in it.
fs::path FindBase() {
  std::error_code error;
  fs::path folder = GetProgramFolder();
  for (int i = 0; i < 3 && !folder.empty(); ++i) {
    // A file of ours, as others may have a folder of that name.
    if (fs::exists(folder / "resources/theme.ini", error)) {
      return folder;
    }
    folder = folder.parent_path();
  }
  const fs::path current = fs::current_path(error);
  return error ? fs::path(".") : current;
}

// In single quotes, where the shell leaves everything as it is.
std::string Quote(const std::string &text) {
  std::string quoted = "'";
  for (const char c : text) {
    quoted += c == '\'' ? std::string("'\\''") : std::string(1, c);
  }
  return quoted + "'";
}

} // namespace

std::string GetResourcePath(const std::string &path) {
  static const fs::path base = FindBase();
  return path.empty() ? path : (base / path).lexically_normal().string();
}

std::string GetProgramCommand(const std::string &name) {
  const fs::path &folder = GetProgramFolder();
  for (const fs::path &path : {folder / name, folder / name / name}) {
    std::error_code error;
    if (fs::is_regular_file(path, error) && access(path.c_str(), X_OK) == 0) {
      return Quote(path.string());
    }
  }
  return name;
}

} // namespace NC::Winland::Util
